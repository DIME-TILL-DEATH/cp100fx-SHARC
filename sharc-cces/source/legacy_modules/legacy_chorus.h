#ifndef LEGACY_CHORUS_H
#define LEGACY_CHORUS_H
#include "legacy_modulation_er.h"
#include "legacy_remaining_controls.h"

/* Original MONO Chorus, all six types (wire 0..5, internal 1..6).
 * Caller owns invocation, valid controls, initialized sine tables and Detune window.
 * A/B are logical pointer slots of the old MONO routine. */
typedef struct {float a,b;} legacy_chorus_pair;
typedef struct {
    float ring[2048],phase,ramp,held_mod;
    unsigned cursor;
    legacy_first_order_state hp,mid_hp,mid_lp;
} legacy_chorus_state;
typedef struct {
    float step,width,dry,wet;
    unsigned delay,type,variant;
    uint8_t rate_wire,width_wire,delay_wire;
    legacy_first_order_coeff hp;
    int enabled;
} legacy_chorus_controls;
static inline float legacy_chorus_width(unsigned type,uint8_t v)
{return 1023.0f*legacy_ctrl_volume(v)*(type>2u?1.5f:1.0f);}
static inline unsigned legacy_chorus_delay(unsigned type,uint8_t v)
{
    unsigned n=(unsigned)(8.062992095947266f*v);
    return type>2u&&type<5u?n/2u:n;
}
static inline float legacy_chorus_step(unsigned type,uint8_t v)
{
    float p=.0002f*legacy_ctrl_volume(v);
    if(type>2u){
        const float inv=.3333333432674408f;
        float q=p*inv;
        p=q-((q*3.0f-p)*inv);
    }
    return p;
}
static inline void legacy_chorus_geometry(legacy_chorus_controls *c)
{
    c->width=legacy_chorus_width(c->type,c->width_wire);
    c->delay=legacy_chorus_delay(c->type,c->delay_wire);
}
static inline void legacy_chorus_rate(legacy_chorus_controls *c)
{c->step=legacy_chorus_step(c->type,c->rate_wire);legacy_chorus_geometry(c);}
/* ID5. On original type 4 (wire3) the rate helper runs again;
 * types 1..3 only change type/variant, types 5/6 leave variant alone. Caller sends initial valid type
 * before other controls. */
static inline int legacy_chorus_set(legacy_chorus_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:{legacy_crossfade_t g=legacy_mod_mix(v);c->dry=g.dry;c->wet=g.wet;break;}
    case 1:c->rate_wire=v;legacy_chorus_rate(c);break;
    case 2:c->width_wire=v;c->width=legacy_chorus_width(c->type,v);break;
    case 3:c->delay_wire=v;c->delay=legacy_chorus_delay(c->type,v);break;
    case 4:
        if(v>5)return 0;
        c->type=(unsigned)v+1u;
        if(c->type<=3u)c->variant=c->type;
        else if(c->type==4u)c->variant=3u;
        if(c->type==4u)legacy_chorus_rate(c);
        break;
    case 5:c->hp=legacy_first_order(legacy_mod_hpf_argument(v),1);break;
    default:return 0;
    }
    return 1;
}
static inline float legacy_chorus_tap(const legacy_chorus_state *s,const legacy_chorus_controls *c,float lfo)
{
    float off=lfo*c->width;
    unsigned n=(unsigned)off,i=(s->cursor+c->delay+n)&2047u;
    float frac=off-(float)n;
    return s->ring[i]*(1.0f-frac)+s->ring[(i+1u)&2047u]*frac;
}
/* Startup125CAF..125CE1: sqrt triangle amplitude window, not a second
 * writable delay ring. Original sqrt/div helpers replaced by sqrtf/division. */
static inline void legacy_chorus_make_window(float win[2048])
{
    const float inv=1.0f/sqrtf(1023.0f);
    for(unsigned i=0;i<2048;i++)win[i]=sqrtf((float)(i<1024u?i:2047u-i))*inv;
}
static inline float legacy_chorus_detune_tap(const legacy_chorus_state *s,float p,const float win[2048])
{
    float off=2047.0f*p;
    unsigned n=(unsigned)off,i=(s->cursor+n)&2047u;
    float frac=off-(float)n;
    return (s->ring[i]*(1.0f-frac)+s->ring[(i+1u)&2047u]*frac)*win[n];
}
static inline float legacy_chorus_half_shift(float p)
{p+=.5f;return p>1.0f?p-1.0f:p;}
/* Three normalized sine tables in original startup, same index with
 * offsets 0,21845,43690 mod65536. Only types3/4 use the sine tables;
 * type5 needs a valid 2048-word window, others may pass NULL.
 * Invalid type returns input without updating state. held_mod mirrors
 * C0061, retained on type changes, used by type6. */
static inline legacy_chorus_pair legacy_chorus_tick(legacy_chorus_state *s,const legacy_chorus_controls *c,
    legacy_chorus_pair in,const float *sine0,const float *sine1,const float *sine2,const float *win)
{
    if(c->type<1u||c->type>6u)return in;
    float h=legacy_first_order_tick(&s->hp,c->hp,in.a);
    s->phase=legacy_mod_phase(s->phase,c->step);
    if(c->type==6u){
        /* Exact startup float32 constants C0068..6A, C006C..6E. */
        const legacy_first_order_coeff hp={0x1.feab8cp-1f,-0x1.feab8cp-1f,0x1.fd571ap-1f};
        const legacy_first_order_coeff lp={0x1.86882p-3f,0x1.86882p-3f,0x1.3cbbeep-1f};
        h=legacy_first_order_tick(&s->mid_hp,hp,h);
        h=legacy_first_order_tick(&s->mid_lp,lp,h);
    }
    s->ring[s->cursor]=h;
    float a,b;
    if(c->type<=2u){
        float t=legacy_mod_triangle(s->phase);
        b=legacy_chorus_tap(s,c,t);
        s->held_mod=1.0f-t;
        a=c->type==1u?b:legacy_chorus_tap(s,c,s->held_mod);
    }else if(c->type<=4u){
        unsigned i=(unsigned)(s->phase*65535.0f);
        float sum=legacy_chorus_tap(s,c,sine0[i])+legacy_chorus_tap(s,c,sine1[i]);
        sum+=legacy_chorus_tap(s,c,sine2[i]);
        b=.5f*sum;a=c->type==3u?b:-b;
        s->held_mod=sine1[i];
    }else if(c->type==5u){
        float p=s->phase,q=1.0f-p;
        b=legacy_chorus_detune_tap(s,p,win)+legacy_chorus_detune_tap(s,legacy_chorus_half_shift(p),win);
        a=legacy_chorus_detune_tap(s,q,win)+legacy_chorus_detune_tap(s,legacy_chorus_half_shift(q),win);
    }else{
        /* The first integer read is discarded. Second read uses retained
         * C0061, even in this apparently static mode. Do not zero it. */
        a=legacy_chorus_tap(s,c,s->held_mod);b=-a;
    }
    legacy_chorus_pair y=in;
    if(c->enabled){
        /* Original normal path reads the second raw slot for BOTH dry terms. */
        float dry=in.b*c->dry;
        y.a=dry+(a*c->wet)*s->ramp;
        y.b=dry+(b*c->wet)*s->ramp;
    }
    s->ramp=legacy_mod_ramp(s->ramp,c->enabled,.01f,.01f);
    s->cursor=(s->cursor-1u)&2047u;
    return y;
}
#endif
