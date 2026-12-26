#ifndef LEGACY_FIR_EXCHANGE_H
#define LEGACY_FIR_EXCHANGE_H
#include "legacy_biquad_dynamics.h"
#include "legacy_remaining_controls.h"

/* Original ordinary MONO route B78D2=0, separated from accelerator
 * hardware, fades, alternate routing, Presence, output master and ISR.
 * Do not assume the two half-IR hardware outputs have exact 4096-tap
 * alignment. Explicit previous FIR returns are inputs to this model. */
enum {LEGACY_FIR_BLOCK=24,LEGACY_CAB_RING=4119,LEGACY_AMP_RING=1047};
typedef struct {float master,level,compensation;int enabled,flat;} legacy_amp_controls;
typedef struct {float volume;int enabled,wet;} legacy_cab_controls;
typedef struct {float amp_input,cab_input;} legacy_fir_latches;
static inline int legacy_amp_set(legacy_amp_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    if(pos==0){c->master=legacy_amp_master(v);c->compensation=legacy_amp_master_compensation(v);return 1;}
    if(pos==2){c->level=legacy_amp_level(v);return 1;}
    return 0;
}
static inline int legacy_cab_set(legacy_cab_controls *c,unsigned pos,uint8_t v)
{
    if(v>127||pos>5)return 0;
    if(pos==0)c->volume=legacy_ctrl_volume(v); /* other MONO positions no-op */
    return 1;
}
static inline float legacy_amp_route(legacy_fir_latches *s,const legacy_amp_controls *c,float x,float amp_return)
{
    if(!c->enabled)return x; /* original input latch holds */
    s->amp_input=(legacy_amp_clip(x*c->master)*c->level)*c->compensation;
    return c->flat?s->amp_input:amp_return;
}
static inline float legacy_cab_route(legacy_fir_latches *s,const legacy_cab_controls *c,float x,float cab_return)
{
    if(!c->enabled)return x; /* original input latch holds */
    s->cab_input=x;
    return c->wet?cab_return:x; /* feed history even with dry output */
}
/* Decode a left-aligned signed PCM24 word, ignoring its low 8 bits.
 * Original 1.19e-7, intentionally not exactly 2^-23. */
static inline float legacy_ir_pcm24(uint32_t wire)
{
    uint32_t u=wire>>8;
    int32_t n=(int32_t)u;
    if(u&0x800000u)n-=0x1000000;
    return (float)n*1.1899999918796311e-7f;
}
typedef struct {
    float primary[LEGACY_CAB_RING],auxiliary[LEGACY_CAB_RING],amp[LEGACY_AMP_RING];
    unsigned cab_cursor,amp_cursor;
} legacy_fir_exchange_state;
/* SW12602E..12608F. Input block has already been captured. A/C/B return
 * arrays were produced earlier by hardware, not computed in this call.
 * No aliasing between inputs, outputs and state. Valid cursors required. */
static inline void legacy_fir_exchange24(legacy_fir_exchange_state *s,float ir_volume,
    const float cab_in[24],const float amp_in[24],
    const float primary_return[24],const float aux_return[24],const float amp_return[24],
    float cabinet_out[24],float amp_out[24])
{
    unsigned ca=s->cab_cursor,cb=s->amp_cursor;
    for(unsigned i=0;i<24;i++){
        s->auxiliary[ca]=s->primary[ca];
        s->primary[ca]=cab_in[i];
        s->amp[cb]=amp_in[i];
        cabinet_out[i]=((primary_return[i]+aux_return[i])*.5f)*ir_volume;
        amp_out[i]=amp_return[i];
        if(++ca==LEGACY_CAB_RING)ca=0;
        if(++cb==LEGACY_AMP_RING)cb=0;
    }
    s->cab_cursor=ca;s->amp_cursor=cb;
}
/* Separate conventional chronological FIR oracle for future IR8192 player.
 * Not a claim of original accelerator alignment/latency/gain.
 * history zeroed by caller, taps[0] multiplies current sample, n>0. */
static inline float legacy_ir_direct_tick(float *history,unsigned *cursor,const float *taps,unsigned n,float x)
{
    unsigned w=*cursor,j=w;history[w]=x;float y=0;
    for(unsigned i=0;i<n;i++){y+=taps[i]*history[j];j=j?j-1:n-1;}
    if(++w==n)w=0;
    *cursor=w;return y;
}
#endif
