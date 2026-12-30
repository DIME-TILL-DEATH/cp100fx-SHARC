/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_time_common.h"
#include <string.h>


const float legacy_time_fir_coeff[LEGACY_TIME_FIR_WORDS]={
    -0.000176f,0.000308f,-0.000184f,-0.000300f,0.000885f,-0.001003f,0.000203f,0.001294f,
    -0.002443f,0.001980f,0.000477f,-0.003657f,0.005076f,-0.002757f,-0.002813f,0.008163f,
    -0.008720f,0.002286f,0.008283f,-0.015740f,0.012924f,0.001386f,-0.019551f,0.028219f,
    -0.016911f,-0.012913f,0.044759f,-0.053615f,0.019785f,0.057632f,-0.156220f,0.238720f,
    0.729167f,0.238720f,-0.156220f,0.057632f,0.019785f,-0.053615f,0.044759f,-0.012913f,
    -0.016911f,0.028219f,-0.019551f,0.001386f,0.012924f,-0.015740f,0.008283f,0.002286f,
    -0.008720f,0.008163f,-0.002813f,-0.002757f,0.005076f,-0.003657f,0.000477f,0.001980f,
    -0.002443f,0.001294f,0.000203f,-0.001003f,0.000885f,-0.000300f,-0.000184f,0.000308f
};

float legacy_time_fir_tick(legacy_time_fir *s,float x)
{
    s->ring[s->cursor]=x;s->cursor=(s->cursor+1u)&63u;
    float a=0.f;
    unsigned first=64u-s->cursor;
    const float *p=s->ring+s->cursor;
    /* Two contiguous spans, same oldest-to-newest additions. */
    for(unsigned i=0u;i<first;++i)a+=legacy_time_fir_coeff[i]*p[i];
    for(unsigned i=first;i<64u;++i)a+=legacy_time_fir_coeff[i]*s->ring[i-first];
    return a;
}

/* Voice FIRs normally have identical cursor after reset and each tick.
 * Preserve independent per-channel accumulation order and handle any
 * unequal cursor without changing the existing scalar semantics. */
legacy_rv_pair cp100fx_er_fir_pair(legacy_time_fir *l,legacy_time_fir *r,float x,float y)
{
    legacy_rv_pair out={0.f,0.f};
    unsigned cursor=l->cursor;
    if(cursor!=r->cursor){
        out.a=legacy_time_fir_tick(l,x);
        out.b=legacy_time_fir_tick(r,y);
        return out;
    }
    l->ring[cursor]=x;r->ring[cursor]=y;
    cursor=(cursor+1u)&63u;
    l->cursor=r->cursor=cursor;
    unsigned first=64u-cursor;
    const float *lp=l->ring+cursor,*rp=r->ring+cursor;
    float a=0.f,b=0.f;
    for(unsigned i=0u;i<first;++i){
        float k=legacy_time_fir_coeff[i];
        a+=k*lp[i];b+=k*rp[i];
    }
    for(unsigned i=first;i<64u;++i){
        float k=legacy_time_fir_coeff[i];
        a+=k*l->ring[i-first];b+=k*r->ring[i-first];
    }
    out.a=a;out.b=b;return out;
}

float legacy_time_return_one(legacy_time_return_channel *s,const legacy_time_return *c,float x)
{
    x=legacy_first_order_tick(&s->hp,c->hp,x);
    x=legacy_first_order_tick(&s->lp,c->lp,x);
    return legacy_time_fir_tick(&s->fir,x);
}

legacy_rv_pair legacy_time_return_tick(legacy_time_return *s,legacy_rv_pair published)
{
    legacy_rv_pair y;
    y.a=legacy_time_return_one(&s->a,s,published.a);
    y.b=legacy_time_return_one(&s->b,s,published.b);
    return y;
}

float legacy_rv_dry(unsigned v)
{float x=fminf(1.0f,(float)(127u-v)/64.0f);return x*x;}

float legacy_rv_wet(unsigned v)
{float x=fminf(1.0f,(float)v/63.0f);return .1f*x*x;}

float legacy_time_lpf_argument(fx_u8 v){return 1000.f+19000.f*legacy_ctrl_square((127.f-v)/127.f);}
float legacy_time_hpf_argument(fx_u8 v){return 20.f+980.f*legacy_ctrl_square(v/127.f);}
