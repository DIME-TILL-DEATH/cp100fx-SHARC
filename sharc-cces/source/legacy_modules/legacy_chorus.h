#ifndef LEGACY_CHORUS_H
#define LEGACY_CHORUS_H
#include "legacy_modulation_er.h"
#include "legacy_remaining_controls.h"

/* Original MONO Chorus, normal types 1..4 only (wire 0..3).
 * Detune/MidSide Dub have different paths and are NOT emulated here.
 * Caller owns invocation, valid controls, and initialized sine table(s).
 * A/B are logical pointer slots of the old MONO routine. */
typedef struct {float a,b;} legacy_chorus_pair;
typedef struct {
    float ring[2048],phase,ramp;
    unsigned cursor;
    legacy_first_order_state hp;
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
 * types 1..3 only change type/variant. Caller sends initial valid type
 * before other controls. No fabricated Detune/MidSide behavior. */
static inline int legacy_chorus_set(legacy_chorus_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:{legacy_crossfade_t g=legacy_mod_mix(v);c->dry=g.dry;c->wet=g.wet;break;}
    case 1:c->rate_wire=v;legacy_chorus_rate(c);break;
    case 2:c->width_wire=v;c->width=legacy_chorus_width(c->type,v);break;
    case 3:c->delay_wire=v;c->delay=legacy_chorus_delay(c->type,v);break;
    case 4:
        if(v>3)return 0;
        c->type=(unsigned)v+1u;
        c->variant=c->type==4u?3u:c->type;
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
/* Three normalized sine tables in original startup, same index with
 * offsets 0,21845,43690 mod65536. For types1/2 tables can be NULL.
 * Invalid/unimplemented type returns input without updating state. */
static inline legacy_chorus_pair legacy_chorus_tick(legacy_chorus_state *s,const legacy_chorus_controls *c,
    legacy_chorus_pair in,const float *sine0,const float *sine1,const float *sine2)
{
    if(c->type<1u||c->type>4u)return in;
    float h=legacy_first_order_tick(&s->hp,c->hp,in.a);
    s->phase=legacy_mod_phase(s->phase,c->step);
    s->ring[s->cursor]=h;
    float a,b;
    if(c->type<=2u){
        float t=legacy_mod_triangle(s->phase);
        b=legacy_chorus_tap(s,c,t);
        a=c->type==1u?b:legacy_chorus_tap(s,c,1.0f-t);
    }else{
        unsigned i=(unsigned)(s->phase*65535.0f);
        float sum=legacy_chorus_tap(s,c,sine0[i])+legacy_chorus_tap(s,c,sine1[i]);
        sum+=legacy_chorus_tap(s,c,sine2[i]);
        b=.5f*sum;a=c->type==3u?b:-b;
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
