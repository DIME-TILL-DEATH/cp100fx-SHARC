#ifndef LEGACY_TIME_RUNTIME_H
#define LEGACY_TIME_RUNTIME_H
#include "legacy_delay_core.h"
#include "legacy_reverb_default.h"
#include "legacy_reverb_io.h"
#include <math.h>
#include <string.h>

/* Research-only half-rate runtime. See docs/legacy_firmware/time-runtime.md.
 * Float32 algebraic library substitutes; no IRQ/concurrency or 48k return path. */
static inline float legacy_time_up(float x,float step){return x<1.0f?x+step:x;}
static inline float legacy_time_down(float x,float step){return x>0.0f?x-step:x;}
/* Wire Tail: 0=On (keep tail), nonzero=Off. Clear only when input fade
 * crosses below zero, not when it lands exactly on zero. Original behavior. */
static inline int legacy_time_normal_fade(float *input,float *tail,int enabled,int tail_off)
{
    int clear=0;
    if(enabled){*input=legacy_time_up(*input,.001f);*tail=1;}
    else{
        *input=legacy_time_down(*input,.01f);
        if(*input<0){*input=0;clear=tail_off!=0;}
        if(tail_off){*tail=legacy_time_down(*tail,.01f);if(*tail<0)*tail=0;}
    }
    return clear;
}
#define LEGACY_DELAY_SINE_WORDS 65536u
/* Startup SW125CE9..125D10, library sin replaced by sinf. */
static inline void legacy_delay_make_sine(float table[LEGACY_DELAY_SINE_WORDS])
{
    for(unsigned i=0;i<LEGACY_DELAY_SINE_WORDS;i++)table[i]=.5f*(1.0f+sinf((float)i*9.587526437826455e-5f));
}
typedef struct {
    float phase,width,step,wet,tail,raw_a,raw_b;
    unsigned offset_wire;
    int hold;
} legacy_delay_runtime;
static inline unsigned legacy_delay_offset_ticks(unsigned period,unsigned v)
{
    const float inv=0.007874015718698502f;
    float q=(float)period*inv;
    q-=((q*127.0f)-(float)period)*inv;
    return (unsigned)((float)v*q);
}
static inline void legacy_delay_offset_set(legacy_delay_runtime *r,legacy_delay_controls *c,unsigned v)
{r->offset_wire=v;c->second_offset=legacy_delay_offset_ticks(c->period,v);}
/* Normal high/low pair only. Invalid period leaves hold asserted; original
 * does not provide this reference API's validation. No concurrent access. */
static inline void legacy_delay_time_high(legacy_delay_runtime *r,legacy_delay_controls *c,uint8_t high)
{r->hold=1;c->period=(unsigned)high<<8;}
static inline int legacy_delay_time_low(legacy_delay_runtime *r,legacy_delay_state *s,legacy_delay_controls *c,uint8_t low)
{
    if(!r->hold)return 0;
    unsigned ms=c->period+low;
    if(ms<1||ms>2730)return 0;
    c->period=24u*ms;c->second_offset=legacy_delay_offset_ticks(c->period,r->offset_wire);
    if(c->reverse_mode)memset(s->ring,0,sizeof s->ring);
    s->reverse=0;r->hold=0;return 1;
}
static inline legacy_rv_pair legacy_delay_runtime_tick(legacy_delay_runtime *r,legacy_delay_state *s,
    legacy_delay_controls *c,const float sine[LEGACY_DELAY_SINE_WORDS],float x,int enabled,int tail_off)
{
    r->phase+=r->step;if(r->phase>1)r->phase=0;
    unsigned i=(unsigned)(r->phase*65535.0f);
    float pos=(float)s->forward+r->width*sine[i];unsigned k=(unsigned)pos;
    if(!r->hold){legacy_delay_result y=legacy_delay_core_tick(s,c,x,k,pos-k);r->raw_a=y.a;r->raw_b=y.b;}
    legacy_rv_pair y={r->raw_a*r->wet*r->tail,r->raw_b*r->wet*r->tail};
    if(legacy_time_normal_fade(&c->input_gain,&r->tail,enabled,tail_off))memset(s->ring,0,sizeof s->ring);
    return y;
}

/* Default mode controls. Wire values 0..127. Nominal Fs=24000. */
static inline float legacy_rv_n(unsigned v){return (float)v/127.0f;}
static inline unsigned legacy_rvd_size_word(unsigned v){return (unsigned)(24+80*sqrtf(legacy_rv_n(v)));}
static inline float legacy_rvd_scale(unsigned size_word)
{
    float p=((float)size_word-64.0f)/64.0f;if(p>0)p*=2;
    return powf(10.0f,p);
}
static inline void legacy_rvd_lengths(legacy_rvd_controls *c,float scale)
{
    static const unsigned comb[8]={1116,1188,1277,1356,1422,1491,1557,1617},ap[4]={225,341,441,556};
    for(unsigned i=0;i<16;i++){
        float x=comb[i%8]*scale;if(i>8)x+=23.0f;
        c->comb_len[i]=(unsigned)(fmaxf(10.0f,x*.5f)+.5f);
    }
    for(unsigned i=0;i<8;i++){
        float x=ap[i%4]*scale;if(i>4)x+=23.0f;
        c->ap_len[i]=(unsigned)(x*.5f+.5f);
    }
}
static inline float legacy_rvd_decay_seconds(unsigned v){return powf(60.0f,legacy_rv_n(v))-.97f;}
static inline void legacy_rvd_gains(legacy_rvd_controls *c,unsigned v)
{
    float t=legacy_rvd_decay_seconds(v);
    for(unsigned i=0;i<16;i++)c->gain[i]=-expf(logf(.001f)*((float)c->comb_len[i]/24000.0f)/t);
}
static inline float legacy_rvd_damping(unsigned v)
{
    unsigned raw=(unsigned)(115.0f*powf(legacy_rv_n(v),.2f));
    return raw<=64?0.0f:(float)(raw-64)/64.1f;
}
static inline float legacy_rv_dry(unsigned v)
{float x=fminf(1.0f,(float)(127u-v)/64.0f);return x*x;}
static inline float legacy_rv_wet(unsigned v)
{float x=fminf(1.0f,(float)v/63.0f);return .1f*x*x;}

/* B7911 and Reverb wire positions11/12 have no proven GUI meaning.
 * Keep raw switches explicit rather than relabeling these transitions. */
typedef struct { float input,tail,wet,wet_step; int latch; } legacy_rv_fades;
static inline int legacy_rv_fade_tick(legacy_rv_fades *s,int enabled,int tail_off,
    int override,int flag11,int flag12)
{
    if(!override){s->wet=legacy_time_up(s->wet,.001f);return legacy_time_normal_fade(&s->input,&s->tail,enabled,tail_off);}
    if(!flag11){s->input=legacy_time_up(s->input,.01f);s->tail=1;}
    else if(!flag12){s->input=legacy_time_down(s->input,.01f);if(s->input<0)s->input=.01f;s->wet=legacy_time_up(s->wet,.01f);return 0;}
    else if(s->latch){s->wet=legacy_time_up(s->wet,.01f);s->input=legacy_time_up(s->input,.01f);return 0;}
    s->wet=legacy_time_down(s->wet,s->wet_step);
    if(s->wet<0){s->wet=0;if(flag11&&flag12)s->latch=1;return 1;}
    return 0;
}
typedef struct {
    legacy_rv_pre_state pre;
    legacy_rvd_state def;
    legacy_rv_state common;
    legacy_rvd_controls dc;
    legacy_rv_controls cc;
    legacy_rv_layout layout;
    legacy_rv_fades fade;
    unsigned type,time_wire,delay;
    float size_gain,scale,phase_step,wet_gain;
} legacy_rv_runtime;
/* Mode setup clears both long allocations, not short delay/pre-delay or
 * other state. Caller has initialized controls and state. */
static inline int legacy_rv_runtime_type(legacy_rv_runtime *r,unsigned type)
{
    if(type>6)return 0;
    if(type&&!legacy_rv_setup(&r->layout,type,r->scale))return 0;
    r->type=type;r->cc.width=type>=5?0:255*r->scale;
    memset(r->def.ring,0,sizeof r->def.ring);memset(r->common.ring,0,sizeof r->common.ring);
    return 1;
}
static inline void legacy_rv_runtime_time(legacy_rv_runtime *r,unsigned v)
{
    r->time_wire=v;legacy_rvd_gains(&r->dc,v);r->cc.time=sqrtf(legacy_rv_n(v));legacy_rv_spring_time(&r->cc,v);
}
static inline int legacy_rv_runtime_size(legacy_rv_runtime *r,unsigned v)
{
    unsigned sz=legacy_rvd_size_word(v);float n=legacy_rv_n(v);
    legacy_rvd_lengths(&r->dc,legacy_rvd_scale(sz));legacy_rvd_gains(&r->dc,r->time_wire);
    memset(r->def.history,0,sizeof r->def.history);memset(r->def.comb_pos,0,sizeof r->def.comb_pos);memset(r->def.ap_pos,0,sizeof r->def.ap_pos);
    r->size_gain=.5f+.01875f*(sz-24u);r->scale=.3f+5.7f*(n*n);
    /* Round-to-float may produce an endpoint just outside setup's domain. */
    if(v==127)r->scale=6.0f;
    return legacy_rv_runtime_type(r,r->type);
}
static inline void legacy_rv_runtime_damping(legacy_rv_runtime *r,unsigned v)
{r->dc.damping=legacy_rvd_damping(v);r->cc.damp1=legacy_rv_n(127-v);r->cc.damp2=legacy_rv_n(v);}
static inline void legacy_rv_runtime_detune(legacy_rv_runtime *r,unsigned v)
{r->phase_step=1.0e-7f+3.937007875265408e-7f*v;r->dc.phase_step=r->phase_step;}
static inline void legacy_rv_runtime_diffusion(legacy_rv_runtime *r,unsigned v)
{r->cc.diffusion=.7f*legacy_rv_n(127-v);}
/* Shared half-rate wet output. The original fade-clear helper 12AACE only
 * clears Default's main allocation, including when a common mode is active.
 * Preserve that observation, not an intentional product-level fix. */
static inline legacy_rv_pair legacy_rv_runtime_tick(legacy_rv_runtime *r,float x,int enabled,int tail_off,
    int override,int flag11,int flag12)
{
    x=legacy_rv_pre_tick(&r->pre,x,r->delay,r->size_gain,r->fade.input);
    legacy_rv_pair y;
    if(!r->type)y=legacy_rvd_tick(&r->def,&r->dc,x);
    else{y=legacy_rv_core(&r->common,&r->layout,&r->cc,x);legacy_rv_post_tick(&r->common,&r->cc,r->phase_step);}
    y.a=y.a*r->wet_gain*r->fade.tail*r->fade.wet;y.b=y.b*r->wet_gain*r->fade.tail*r->fade.wet;
    if(legacy_rv_fade_tick(&r->fade,enabled,tail_off,override,flag11,flag12))memset(r->def.ring,0,sizeof r->def.ring);
    return y;
}
#endif
