/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_chorus.h"
#include <string.h>


float legacy_chorus_width(unsigned type,fx_u8 v)
{return 1023.0f*legacy_ctrl_volume(v)*(type>2u?1.5f:1.0f);}

unsigned legacy_chorus_delay(unsigned type,fx_u8 v)
{
    unsigned n=(unsigned)(8.062992095947266f*v);
    return type>2u&&type<5u?n/2u:n;
}

float legacy_chorus_step(unsigned type,fx_u8 v)
{
    float p=.0002f*legacy_ctrl_volume(v);
    if(type>2u){
        const float inv=.3333333432674408f;
        float q=p*inv;
        p=q-((q*3.0f-p)*inv);
    }
    return p;
}

void legacy_chorus_geometry(legacy_chorus_controls *c)
{
    c->width=legacy_chorus_width(c->type,c->width_wire);
    c->delay=legacy_chorus_delay(c->type,c->delay_wire);
}

void legacy_chorus_rate(legacy_chorus_controls *c)
{c->step=legacy_chorus_step(c->type,c->rate_wire);legacy_chorus_geometry(c);}

int legacy_chorus_set(legacy_chorus_controls *c,unsigned pos,fx_u8 v)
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
        legacy_chorus_rate(c);
        break;
    case 5:c->hp=legacy_first_order(legacy_mod_hpf_argument(v),1);break;
    default:return 0;
    }
    return 1;
}

float legacy_chorus_tap(const legacy_chorus_state *s,const legacy_chorus_controls *c,float lfo)
{
    float off=lfo*c->width;
    unsigned n=(unsigned)off,i=(s->cursor+c->delay+n)&2047u;
    float frac=off-(float)n;
    return s->ring[i]*(1.0f-frac)+s->ring[(i+1u)&2047u]*frac;
}

void legacy_chorus_make_window(float win[2048])
{
    const float inv=1.0f/sqrtf(1023.0f);
    for(unsigned i=0;i<2048;i++)win[i]=sqrtf((float)(i<1024u?i:2047u-i))*inv;
}

float legacy_chorus_detune_tap(const legacy_chorus_state *s,float p,const float win[1024])
{
    float off=2047.0f*p;
    unsigned n=(unsigned)off,i=(s->cursor+n)&2047u;
    float frac=off-(float)n;
    return (s->ring[i]*(1.0f-frac)+s->ring[(i+1u)&2047u]*frac)*win[n<1024u?n:2047u-n];
}

float legacy_chorus_half_shift(float p)
{p+=.5f;return p>1.0f?p-1.0f:p;}

static void chorus_input(legacy_chorus_state *s,const legacy_chorus_controls *c,float in)
{
    float h=legacy_first_order_tick(&s->hp,c->hp,in);
    s->phase=legacy_mod_phase(s->phase,c->step);
    if(c->type==6u){
        /* Exact startup float32 constants C0068..6A, C006C..6E. */
        const legacy_first_order_coeff hp={0x1.feab8cp-1f,-0x1.feab8cp-1f,0x1.fd571ap-1f};
        const legacy_first_order_coeff lp={0x1.86882p-3f,0x1.86882p-3f,0x1.3cbbeep-1f};
        h=legacy_first_order_tick(&s->mid_hp,hp,h);
        h=legacy_first_order_tick(&s->mid_lp,lp,h);
    }
    s->ring[s->cursor]=h;
}

static float chorus_three_taps(legacy_chorus_state *s,const legacy_chorus_controls *c,
    const float *sine0,const float *sine1,const float *sine2)
{
    unsigned i=(unsigned)(s->phase*65535.0f);
    float l0=sine0?sine0[i]:legacy_lfo_normalized(i);
    float l1=sine1?sine1[i]:legacy_lfo_normalized(i+21845u);
    float l2=sine2?sine2[i]:legacy_lfo_normalized(i+43690u);
    float sum=legacy_chorus_tap(s,c,l0)+legacy_chorus_tap(s,c,l1);
    sum+=legacy_chorus_tap(s,c,l2);
    s->held_mod=l1;
    return .5f*sum;
}

static float chorus_detune(const legacy_chorus_state *s,float p,const float *win)
{
    return legacy_chorus_detune_tap(s,p,win)+
           legacy_chorus_detune_tap(s,legacy_chorus_half_shift(p),win);
}

static void chorus_advance(legacy_chorus_state *s,const legacy_chorus_controls *c)
{
    s->ramp=legacy_mod_ramp(s->ramp,c->enabled,.01f,.01f);
    s->cursor=(s->cursor-1u)&2047u;
}

legacy_chorus_pair legacy_chorus_tick(legacy_chorus_state *s,const legacy_chorus_controls *c,
    legacy_chorus_pair in,const float *sine0,const float *sine1,const float *sine2,const float *win)
{
    if(c->type<1u||c->type>6u)return in;
    chorus_input(s,c,in.a);
    float a,b;
    if(c->type<=2u){
        float t=legacy_mod_triangle(s->phase);
        b=legacy_chorus_tap(s,c,t);
        s->held_mod=1.0f-t;
        a=c->type==1u?b:legacy_chorus_tap(s,c,s->held_mod);
    }else if(c->type<=4u){
        b=chorus_three_taps(s,c,sine0,sine1,sine2);
        a=c->type==3u?b:-b;
    }else if(c->type==5u){
        float p=s->phase,q=1.0f-p;
        b=chorus_detune(s,p,win);
        a=chorus_detune(s,q,win);
    }else{
        /* The first integer read is discarded. Second read uses retained
         * C0061, even in this apparently static mode. Do not zero it. */
        s->held_mod=.5f;a=legacy_chorus_tap(s,c,s->held_mod);b=-a;
    }
    legacy_chorus_pair y=in;
    if(c->enabled){
        /* Original normal path reads the second raw slot for BOTH dry terms. */
        float dry=in.b*c->dry;
        y.a=dry+(a*c->wet)*s->ramp;
        y.b=dry+(b*c->wet)*s->ramp;
    }
    chorus_advance(s,c);
    return y;
}


float legacy_chorus_tick_mono(legacy_chorus_state *s,const legacy_chorus_controls *c,
    float in,const float *sine0,const float *sine1,const float *sine2,const float *win)
{
    if(c->type<1u||c->type>6u)return in;
    chorus_input(s,c,in);
    float a;
    if(c->type<=2u){
        float t=legacy_mod_triangle(s->phase);
        s->held_mod=1.0f-t;
        a=legacy_chorus_tap(s,c,c->type==1u?t:s->held_mod);
    }else if(c->type<=4u){
        float sum=chorus_three_taps(s,c,sine0,sine1,sine2);
        a=c->type==3u?sum:-sum;
    }else if(c->type==5u){
        a=chorus_detune(s,1.0f-s->phase,win);
    }else{
        s->held_mod=.5f;
        a=legacy_chorus_tap(s,c,s->held_mod);
    }
    float y=c->enabled?in*c->dry+(a*c->wet)*s->ramp:in;
    chorus_advance(s,c);
    return y;
}
