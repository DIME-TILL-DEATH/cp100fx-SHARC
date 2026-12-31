#include <assert.h>
#include "../source/dsp/accel_resource.h"
#include <math.h>
#include <stdio.h>
#include "../source/modules/ir/ir.h"
#include "../source/control/wire.h"
#include "../source/control/modules.h"
#include "../source/control/octets.h"
extern int test_fira_stall;
extern unsigned int test_fira_submits;
static float l[32], r[32], ram[IR_TAPS];
static float coefficients[2][IR_TAPS], history[IR_HISTORY];
static volatile float output[2][32];
static cp100fx_ir_context_t instance = {
    .coefficients = coefficients, .history = history, .output = output
};
void *cp100fx_dsp_context(unsigned int id)
{ return id == CP100FX_DSP_MODULE_IR ? &instance : 0; }
static cp100fx_dsp_block_t b = {l,r,32};
static void set(unsigned int p, unsigned int v)
{
    /* Exercise the actual wire register mapping, not just the module. */
    unsigned int wire = p == CP100FX_DSP_PARAM_ENABLE ? IR_ENABLE :
                        p == CP100FX_DSP_PARAM_VOLUME ? IR_VOLUME : IR_PAN;
    unsigned int value[2];
    put16(value, v);
    assert(ir_write(wire, value));
}
int cp100fx_dsp_set_parameter(unsigned int module,unsigned int p,unsigned int v)
{ return module == CP100FX_DSP_MODULE_IR && cp100fx_ir.set_parameter(&instance,p,v); }
static int tick(float left,float right)
{
    for (unsigned int i=0;i<32;++i) { l[i]=left; r[i]=right; }
    return cp100fx_ir.needs_process(&instance) ? cp100fx_ir.process(&instance,&b) : 0;
}
static void near(float a,float z) { assert(fabsf(a-z)<1e-5f); }
static unsigned int frame[WIRE_MAX_BODY];
static void write(unsigned int p)
{
    unsigned int n=wire_length(WIRE_IR,p)-2,crc=wire_crc16_start(WIRE_IR,p);
    for(unsigned int i=0;i<n;++i)crc=wire_crc16_octet(crc,frame[i]);
    put16(frame+n,crc);
    assert(ir_write(p,frame));
}
static unsigned int status(void)
{
    unsigned int data[NAM_STATUS_BYTES];
    assert(ir_read(IR_STATUS,data));
    return data[NAM_STATE_OFFSET];
}
static void upload(int bad)
{
    unsigned int crc=0xffffffffu;
    for(unsigned int i=0;i<IR_IMAGE_BYTES;++i){
        /* h[0] = positive max PCM, h[4095] = -8388608. */
        unsigned int x=i==0||i==1?255u:i==2?127u:i==IR_IMAGE_BYTES-1?128u:0u;
        crc^=x;
        for(unsigned int j=0;j<8;++j)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    put16(frame,1u+bad);
    frame[NAM_PROFILE_OFFSET]=IR_PCM24;
    put32(frame+NAM_CRC32_OFFSET,(crc^0xffffffffu)^(unsigned int)bad);
    write(IR_BEGIN); assert(status()==IR_RECEIVING);
    for(unsigned int n=0;n<IR_CHUNKS;++n){
        put16(frame+NAM_INDEX_OFFSET,n);
        for(unsigned int i=0;i<NAM_CHUNK_BYTES;++i){
            unsigned int j=n*NAM_CHUNK_BYTES+i;
            frame[NAM_PAYLOAD_OFFSET+i]=j==0||j==1?255u:j==2?127u:j==IR_IMAGE_BYTES-1?128u:0u;
        }
        write(IR_DATA);
    }
    write(IR_COMMIT);
    assert(status()==(bad?IR_FAILED:IR_VERIFIED));
    if(!bad)write(IR_ACTIVATE);
}
int main(void)
{
    cp100fx_accel_init(0u);
    assert(cp100fx_ir.init(&instance) && cp100fx_ir.reset(&instance));
    assert(!cp100fx_ir.needs_process(&instance));
    assert(!cp100fx_ir.set_parameter(&instance,CP100FX_DSP_PARAM_VOLUME,128));
    assert(!cp100fx_ir.set_parameter(&instance,CP100FX_DSP_PARAM_PAN,128));
    const float default_gain = (82.f / 127.f) * (82.f / 127.f);
    assert(IR_DEFAULT_VOLUME == 82);
    upload(0);
    assert(status()==IR_SWITCHING);
    for(unsigned int i=0;i<135;++i){ tick(.25f,-.5f); ir_service(); }
    assert(instance.ir_state==IR_ACTIVE && status()==IR_PLAYING);
    const float hp = 8388607.f * 1.19e-7f, hn = -8388608.f * 1.19e-7f;
    const float norm = 1.f / sqrtf(hp*hp + hn*hn);
    /* Equal/opposite endpoint coefficients, settled DC cancels. */
    near(l[31],.25f*(hp+hn)*norm*default_gain); near(r[31],l[31]);
    /* New impulse while the ring wraps. Only left is fed; one block latency. */
    assert(tick(0.f,1.f)>0);
    l[0]=1.f;
    for(unsigned int i=1;i<32;++i)l[i]=0.f;
    assert(cp100fx_ir.process(&instance,&b)>0);
    tick(0.f,1.f);
    near(l[0],(hp+.25f*hn)*norm*default_gain);
    near(r[0],l[0]);
    /* Hot swap after a full history: keep wet output and one job/block.
     * Choose a delayed-only new impulse; its first output needs old history. */
    for (unsigned int i=0;i<140;++i) tick(.25f,.9f);
    /* Source-independent writer: an incomplete or competing writer
     * cannot publish a bank or abort the current owner's staging. */
    unsigned int ticket = ir_stage_begin(&instance);
    assert(ticket && !ir_stage_begin(&instance));
    assert(!ir_stage_activate(&instance, ticket) && !ir_stage_finish(&instance, ticket));
    assert(!ir_stage_write(&instance, ticket+1u,ram,1u));
    ir_stage_abort(&instance, ticket+1u);
    ram[IR_TAPS-1u] = .5f;
    assert(ir_stage_write(&instance, ticket,ram,IR_TAPS/2u));
    assert(!ir_stage_finish(&instance, ticket));
    assert(ir_stage_write(&instance, ticket,ram+IR_TAPS/2u,IR_TAPS/2u));
    assert(!ir_stage_write(&instance, ticket,ram,1u));
    assert(ir_stage_finish(&instance, ticket));
    assert(!ir_stage_write(&instance, ticket,ram,1u));
    assert(ir_stage_activate(&instance, ticket));
    unsigned int before_swap = test_fira_submits;
    assert(tick(.25f,.9f)>0);
    assert(!ir_activation_status(&instance, ticket) && !ir_stage_begin(&instance));
    assert(instance.ir_warm_remaining == 0u && instance.ir_state == IR_ACTIVE);
    near(l[31],0.f); near(r[31],0.f);
    assert(tick(.25f,.9f)>0);
    assert(ir_activation_status(&instance, ticket) == 1 && instance.ir_state == IR_ACTIVE);
    assert(status()==IR_FAILED); /* previous SPI CRC is no longer active */
    assert(instance.ir_warm_remaining == 0u && test_fira_submits == before_swap + 2u);
    near(l[31],.25f*default_gain); near(r[31],.25f*default_gain);
    tick(.25f,.9f); near(l[0],.25f*default_gain); near(r[0],.25f*default_gain);

    /* Verify unity maximum and the quadratic curve independently of
     * the startup setting. Settled normalized FIR return is .25 on both channels. */
    set(CP100FX_DSP_PARAM_VOLUME,127);
    tick(.25f,.9f); near(l[31],.25f); near(r[31],.25f);
    set(CP100FX_DSP_PARAM_VOLUME,63);
    tick(.25f,.9f);
    near(l[31],.25f*(63.f/127.f)*(63.f/127.f)); near(r[31],l[31]);

    /* Distinct bank gains must not leak into each other's wet blocks.
     * Quiet impulse is limited to 16x; zero impulse remains silent. */
    set(CP100FX_DSP_PARAM_VOLUME,127);
    tick(.25f,.9f);
    unsigned int quiet = ir_stage_begin(&instance);
    assert(quiet);
    ram[IR_TAPS-1u] = .01f;
    assert(ir_stage_write(&instance, quiet,ram,IR_TAPS) && ir_stage_finish(&instance, quiet));
    assert(ir_stage_activate(&instance, quiet));
    tick(.25f,.9f);
    near(l[0],.25f*(31.f/32.f)); /* old bank gain = 2 */
    tick(.25f,.9f);
    near(l[31],.25f*.01f*16.f);
    assert(ir_activation_status(&instance, quiet)==1 && ir_activation_status(&instance, ticket)<0);

    unsigned int invalid = ir_stage_begin(&instance);
    assert(invalid);
    ram[0] = NAN;
    assert(!ir_stage_write(&instance, invalid,ram,IR_TAPS));
    assert(!ir_stage_finish(&instance, invalid) && !ir_stage_activate(&instance, invalid));
    tick(.25f,.9f); near(l[31],.25f*.01f*16.f);

    unsigned int zero = ir_stage_begin(&instance);
    assert(zero);
    ram[0] = ram[IR_TAPS-1u] = 0.f;
    assert(ir_stage_write(&instance, zero,ram,IR_TAPS) && ir_stage_finish(&instance, zero));
    assert(ir_stage_activate(&instance, zero));
    tick(.25f,.9f); tick(.25f,.9f);
    near(l[31],0.f); near(r[31],0.f);

    /* Aborted/partial writes do not lock the next RAM or SPI load. */
    unsigned int aborted = ir_stage_begin(&instance);
    assert(aborted && ir_stage_write(&instance, aborted,ram,1u));
    ir_stage_abort(&instance, aborted);
    ticket = ir_stage_begin(&instance);
    assert(ticket && ticket != aborted);
    assert(!ir_stage_write(&instance, aborted,ram,1u));
    ram[0] = .5f;
    assert(ir_stage_write(&instance, ticket,ram,IR_TAPS) && ir_stage_finish(&instance, ticket));
    assert(ir_stage_activate(&instance, ticket));
    tick(.25f,.9f); tick(.25f,.9f);
    near(l[31],.25f); near(r[31],.25f);

    /* Right hard pan suppresses left, zero volume mutes. */
    set(CP100FX_DSP_PARAM_PAN,127);
    tick(.25f,1.f); near(l[31],0.f); near(r[31],.25f);
    set(CP100FX_DSP_PARAM_PAN,0);
    tick(.25f,1.f); near(l[31],.25f); near(r[31],0.f);
    set(CP100FX_DSP_PARAM_VOLUME,0); tick(.25f,1.f);
    near(l[31],0.f); near(r[31],0.f);
    upload(1); assert(instance.ir_state==IR_ACTIVE);
    set(CP100FX_DSP_PARAM_ENABLE,0);
    for(unsigned int i=0;i<4;++i)tick(.1f,.2f);
    assert(instance.ir_state==IR_OFF && !cp100fx_ir.needs_process(&instance));
    unsigned int jobs=test_fira_submits;
    tick(.1f,.2f); assert(jobs==test_fira_submits);
    near(l[0],.1f); near(r[0],.2f);
    set(CP100FX_DSP_PARAM_ENABLE,1);
    for(unsigned int i=0;i<129;++i)assert(tick(.1f,.2f)==0);
    test_fira_stall=1;
    assert(tick(.1f,.2f)==-1 && instance.ir_state==IR_FAULT && instance.ir_misses==1);
    assert(instance.ir_fault_reason == IR_FAULT_DMA_DEADLINE);
    near(l[0],.1f); near(r[0],.2f);
    assert(!cp100fx_ir.needs_process(&instance));

    /* A new BEGIN after an audio fault must report the original fault,
     * not the generic unavailable-bank error. */
    put16(frame, 99u);
    frame[NAM_PROFILE_OFFSET] = IR_PCM24;
    put32(frame + NAM_CRC32_OFFSET, 0u);
    write(IR_BEGIN);
    unsigned int failed[NAM_STATUS_BYTES];
    assert(ir_read(IR_STATUS, failed));
    assert(failed[NAM_STATE_OFFSET] == IR_FAILED &&
           failed[NAM_ERROR_OFFSET] == IR_AUDIO_FAILED);
    puts("IR SPI/RAM staging, normalization, bank identity, pan, bypass and deadline fault PASS");
    return 0;
}
