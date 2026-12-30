#include "modules.h"
#include "wire.h"
#include "octets.h"
#include "../modules/nam/pipeline/nam_profile_mode.h"

#if !CP100FX_NAM_PROFILE
#include "../modules/nam/nam_update.h"
#include "../modules/nam/nam.h"

static struct {
    unsigned int id, next, crc;
    enum WireNamState state;
    enum WireNamError error;
} upload;

static unsigned int frame_crc(unsigned int address, unsigned int parameter,
        const volatile unsigned int *data, unsigned int count)
{
    unsigned int crc = wire_crc16_start(address, parameter);
    while (count--) crc = wire_crc16_octet(crc, *data++);
    return crc;
}

static void fail(enum WireNamError error)
{
    upload.error = error;
    upload.state = NAM_FAILED;
}

int nam_read(unsigned int parameter, volatile unsigned int *data)
{
    unsigned int count = NAM_STATUS_BYTES - NAM_CRC_BYTES;
    put16(data + NAM_ID_OFFSET, upload.id);
    data[NAM_STATE_OFFSET] = upload.state;
    data[NAM_ERROR_OFFSET] = upload.error;
    put16(data + NAM_NEXT_OFFSET, upload.next);
    put32(data + NAM_STATUS_CRC32_OFFSET, upload.crc);
    put16(data + count, frame_crc(WIRE_READ | WIRE_NAM, parameter, data, count));
    return 1;
}

static int begin(unsigned int id, const volatile unsigned int *data)
{
    if (!id || data[NAM_PROFILE_OFFSET] != NAM_PROFILE_FULL) return 0;
    upload.id = id;
    upload.crc = get32(data + NAM_CRC32_OFFSET);
    upload.next = 0;
    upload.error = NAM_OK;
    upload.state = NAM_RECEIVING;
    if (nam_update_capacity() * 4u != NAM_IMAGE_BYTES) fail(NAM_NO_MEMORY);
    return 1;
}

static int receive_chunk(const volatile unsigned int *data)
{
    unsigned int offset, i;
    const volatile unsigned int *payload = data + NAM_PAYLOAD_OFFSET;
    if (upload.state != NAM_RECEIVING || upload.next >= NAM_CHUNKS ||
        get16(data + NAM_INDEX_OFFSET) != upload.next) return 0;
    offset = upload.next * NAM_CHUNK_BYTES;
    for (i = 0; i < NAM_CHUNK_BYTES && offset + i < NAM_IMAGE_BYTES; i += 4)
        nam_update_store((offset + i) / 4u, get32(payload + i));
    ++upload.next;
    return 1;
}

int nam_write(unsigned int parameter, const volatile unsigned int *data)
{
    cp100fx_nam_context_t *ctx = cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM);
    unsigned int id, count;
    if (!ctx) return 0;
    /* A scalar enable is not a bulk frame. Installation owns the enable
     * request until its warmup/activation acknowledgement has completed. */
    if (parameter == NAM_ENABLE) {
        const unsigned int value = get16(data);
        if (upload.state == NAM_SWITCHING || value > 1u ||
            (value && ctx->status != 2)) return 0;
        return cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM,
                                         CP100FX_DSP_PARAM_ENABLE, value);
    }
    id = get16(data + NAM_ID_OFFSET);
    count = wire_length(WIRE_NAM, parameter) - NAM_CRC_BYTES;
    /* After ACTIVATE the hot-pool swap has to finish, even if the MCU resets. */
    if (upload.state == NAM_SWITCHING ||
        frame_crc(WIRE_NAM, parameter, data, count) != get16(data + count)) return 0;
    if (parameter == NAM_BEGIN) return begin(id, data);
    if (!id || id != upload.id) return 0;
    switch (parameter) {
    case NAM_DATA:
        return receive_chunk(data);
    case NAM_COMMIT:
        if (upload.state != NAM_RECEIVING || upload.next != NAM_CHUNKS) return 0;
        nam_update_check(upload.crc);
        upload.state = NAM_CHECKING;
        return 1;
    case NAM_ACTIVATE:
        if (upload.state != NAM_VERIFIED) return 0;
        nam_update_activate();
        upload.state = NAM_SWITCHING;
        return 1;
    case NAM_ABORT:
        if (upload.state == NAM_PLAYING) return 0;
        upload.state = NAM_IDLE;
        upload.next = 0;
        upload.error = NAM_OK;
        return 1;
    default: return 0;
    }
}

void nam_service(void)
{
    int result;
    switch (upload.state) {
    case NAM_CHECKING:
        result = nam_update_verify();
        if (result < 0) fail(NAM_BAD_IMAGE);
        else if (result > 0) upload.state = NAM_VERIFIED;
        break;
    case NAM_SWITCHING:
        result = nam_update_poll();
        if (result < 0) fail(result == -2 ? NAM_AUDIO_FAILED : NAM_LOAD_FAILED);
        else if (result > 0) upload.state = NAM_PLAYING;
        break;
    case NAM_PLAYING:
        if (nam_update_fault()) fail(NAM_AUDIO_FAILED);
        break;
    default: break;
    }
}
#endif
