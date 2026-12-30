#include "modules.h"
#include "wire.h"
#include "octets.h"
#include "../modules/ir/ir.h"
#if CP100FX_IR_AVAILABLE

/* Upload state is independent of audio state and NAM. A bad image does not
 * replace active coefficients. CRC32 covers all padded PCM24 octets. */
static struct {
    unsigned int id, next, crc, running, ticket;
    enum WireIrState state;
    enum WireIrError error;
} upload;

static unsigned int checksum(unsigned int address, unsigned int parameter,
                             const volatile unsigned int *data, unsigned int count)
{
    unsigned int crc = wire_crc16_start(address, parameter);
    while (count--) crc = wire_crc16_octet(crc, *data++);
    return crc;
}
static void fail(cp100fx_ir_context_t *ctx, enum WireIrError e)
{
    ir_stage_abort(ctx, upload.ticket);
    upload.state = IR_FAILED;
    upload.error = e;
}

static unsigned int crc32_octet(unsigned int crc, unsigned int octet)
{
    static const unsigned int table[16] = {
        0u, 0x1db71064u, 0x3b6e20c8u, 0x26d930acu,
        0x76dc4190u, 0x6b6b51f4u, 0x4db26158u, 0x5005713cu,
        0xedb88320u, 0xf00f9344u, 0xd6d6a3e8u, 0xcb61b38cu,
        0x9b64c2b0u, 0x86d3d2d4u, 0xa00ae278u, 0xbdbdf21cu
    };
    crc ^= octet;
    crc = (crc >> 4) ^ table[crc & 15u];
    return (crc >> 4) ^ table[crc & 15u];
}

int ir_read(unsigned int parameter, volatile unsigned int *data)
{
    unsigned int count = NAM_STATUS_BYTES - NAM_CRC_BYTES;
    if (parameter != IR_STATUS) return 0;
    ir_service(); /* RAM may have superseded the previous SPI image. */
    put16(data + NAM_ID_OFFSET, upload.id);
    data[NAM_STATE_OFFSET] = upload.state;
    data[NAM_ERROR_OFFSET] = upload.error;
    put16(data + NAM_NEXT_OFFSET, upload.next);
    put32(data + NAM_STATUS_CRC32_OFFSET, upload.crc);
    put16(data + count, checksum(WIRE_READ | WIRE_IR, parameter, data, count));
    return 1;
}
int ir_write(unsigned int parameter, const volatile unsigned int *data)
{
    cp100fx_ir_context_t *ctx = cp100fx_dsp_context(CP100FX_DSP_MODULE_IR);
    unsigned int i, n, id;
    if (!ctx) return 0;
    if (parameter == IR_ENABLE || parameter == IR_VOLUME || parameter == IR_PAN) {
        unsigned int p = parameter == IR_ENABLE ? CP100FX_DSP_PARAM_ENABLE :
                         parameter == IR_VOLUME ? CP100FX_DSP_PARAM_VOLUME : CP100FX_DSP_PARAM_PAN;
        return cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_IR, p, get16(data));
    }
    n = wire_length(WIRE_IR, parameter) - NAM_CRC_BYTES;
    id = get16(data);
    if (!id || upload.state == IR_SWITCHING ||
        checksum(WIRE_IR, parameter, data, n) != get16(data + n)) return 0;
    if (parameter == IR_BEGIN) {
        if (data[NAM_PROFILE_OFFSET] != IR_PCM24) return 0;
        /* Only replace this receiver's own unfinished staging session. */
        ir_stage_abort(ctx, upload.ticket);
        upload.id = id;
        upload.crc = get32(data + NAM_CRC32_OFFSET);
        upload.running = 0xffffffffu;
        upload.next = 0u;
        upload.error = IR_OK;
        upload.state = IR_RECEIVING;
        upload.ticket = ir_stage_begin(ctx);
        if (!upload.ticket) fail(ctx, ctx->ir_state == IR_FAULT ? IR_AUDIO_FAILED : IR_UNAVAILABLE);
        return 1;
    }
    if (id != upload.id) return 0;
    switch (parameter) {
    case IR_DATA:
        if (upload.state != IR_RECEIVING || upload.next >= IR_CHUNKS ||
            get16(data + NAM_INDEX_OFFSET) != upload.next) return 0;
        data += NAM_PAYLOAD_OFFSET;
        for (i = 0u; i < NAM_CHUNK_BYTES; ++i)
            upload.running = crc32_octet(upload.running, data[i]);
        /* Small decode span, not another coefficient bank. Avoid a
         * separate foreground writer call for each of the 512 samples. */
        for (i = 0u; i < NAM_CHUNK_BYTES;) {
            float samples[16];
            unsigned int count = 0u;
            while (count < 16u && i < NAM_CHUNK_BYTES) {
                unsigned int raw = data[i] | (data[i+1u] << 8) | (data[i+2u] << 16);
                int sample = (int)(raw & 0x7fffffu) - ((raw & 0x800000u) ? 8388608 : 0);
                samples[count++] = (float)sample * 1.19e-7f;
                i += 3u;
            }
            if (!ir_stage_write(ctx, upload.ticket, samples, count)) {
                fail(ctx, ctx->ir_state == IR_FAULT ? IR_AUDIO_FAILED : IR_BAD_IMAGE);
                return 1;
            }
        }
        ++upload.next;
        return 1;
    case IR_COMMIT:
        if (upload.state != IR_RECEIVING || upload.next != IR_CHUNKS) return 0;
        if (ctx->ir_state == IR_FAULT) fail(ctx, IR_AUDIO_FAILED);
        else if ((upload.running ^ 0xffffffffu) != upload.crc ||
                 !ir_stage_finish(ctx, upload.ticket)) fail(ctx, IR_BAD_IMAGE);
        else upload.state = IR_VERIFIED;
        return 1;
    case IR_ACTIVATE:
        if (upload.state != IR_VERIFIED) return 0;
        if (!ir_stage_activate(ctx, upload.ticket))
            fail(ctx, ctx->ir_state == IR_FAULT ? IR_AUDIO_FAILED : IR_UNAVAILABLE);
        else upload.state = IR_SWITCHING;
        return 1;
    case IR_ABORT:
        if (upload.state == IR_PLAYING) return 0;
        ir_stage_abort(ctx, upload.ticket);
        upload.ticket = 0u;
        upload.state = IR_IDLE;
        upload.next = 0u;
        upload.error = IR_OK;
        return 1;
    default: return 0;
    }
}
void ir_service(void)
{
    cp100fx_ir_context_t *ctx = cp100fx_dsp_context(CP100FX_DSP_MODULE_IR);
    if (!ctx) return;
    if (upload.state == IR_SWITCHING || upload.state == IR_PLAYING) {
        const int result = ir_activation_status(ctx, upload.ticket);
        if (result < 0)
            fail(ctx, ctx->ir_state == IR_FAULT ? IR_AUDIO_FAILED : IR_UNAVAILABLE);
        else if (result > 0)
            upload.state = IR_PLAYING;
    }
}
#endif
