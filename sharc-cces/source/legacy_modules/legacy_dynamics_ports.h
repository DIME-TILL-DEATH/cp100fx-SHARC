#ifndef LEGACY_DYNAMICS_PORTS_H
#define LEGACY_DYNAMICS_PORTS_H
#include "legacy_filter_dynamics.h"
#include "legacy_biquad_dynamics.h"

/* Research-only ID28/29 adapters. Existing mathematical kernels are shared.
 * Preset values are explicit inputs, not invented original power-on defaults.
 * Gate detector advances even when its application is bypassed in MONO.
 * Legacy reopening may leave a negative gain for one frame; retain it here. */
static inline void legacy_gate_reset(legacy_gate_state *s)
{
    *s=(legacy_gate_state){0,0,LEGACY_GATE_CLOSED};
}
static inline int legacy_gate_set(legacy_gate_coeff *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:{int db=(int)-(17.0f+0x1.1a3468p-1f*(127.0f-v));c->threshold=expf(0x1.d791c6p-4f*db);break;}
    case 1:c->attack=1000.0f/(48000.0f*(10u*v+1u));break;
    case 2:c->decay=1000.0f/(48000.0f*(10u*v+10u));break;
    default:return 0;
    }
    return 1;
}
static inline float legacy_gate_apply(float x,float gain,int enabled)
{return enabled?x*gain:x;}
static inline float legacy_gate_process(legacy_gate_state *s,legacy_gate_coeff c,float x,int enabled)
{return legacy_gate_apply(x,legacy_gate_tick(s,c,x),enabled);}

typedef struct {
    float threshold_db,ratio_makeup,slope,attack,release,output_db,output_gain;
} legacy_compressor_controls;
/* Call with initialized controls; all setters recalculate makeup in MONO. */
static inline int legacy_compressor_set(legacy_compressor_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:c->threshold_db=(float)(int)-(24.0f+sqrtf((float)v)*(36.0f/sqrtf(127.0f)));break;
    case 1:c->ratio_makeup=legacy_comp_makeup_ratio(v);c->slope=legacy_comp_slope(v);break;
    case 2:c->output_db=(float)(unsigned)(0x1.42850ap-3f*v);break;
    case 3:c->attack=legacy_comp_attack_coeff(v);break;
    case 4:c->release=legacy_comp_release_coeff(v);break;
    default:return 0;
    }
    if(c->ratio_makeup>0)c->output_gain=legacy_compressor_makeup(c->threshold_db,c->ratio_makeup,c->output_db);
    return 1;
}
/* Reference initialization from explicit wire preset, not a reconstruction
 * of all startup calls. No division by uninitialized ratio. */
static inline int legacy_compressor_init(legacy_compressor_controls *c,const uint8_t wire[5])
{
    for(unsigned i=0;i<5;i++)if(wire[i]>127)return 0;
    *c=(legacy_compressor_controls){0};
    for(unsigned i=0;i<5;i++)legacy_compressor_set(c,i,wire[i]);
    return 1;
}
static inline float legacy_compressor_process(legacy_compressor_state *s,const legacy_compressor_controls *c,float x,int enabled)
{
    if(!enabled)return x;
    return legacy_compressor_sample(s,x,c->threshold_db,c->slope,c->attack,c->release,c->output_gain);
}
#endif
