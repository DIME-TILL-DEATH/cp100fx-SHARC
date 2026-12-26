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
    float a=0;
    for(unsigned i=0;i<64;i++)a+=legacy_time_fir_coeff[i]*s->ring[(s->cursor+i)&63u];
    return a;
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

void legacy_time_capture(legacy_time_mailbox *m,unsigned parity,legacy_rv_pair x)
{if(!parity)m->send=x;}

legacy_rv_pair legacy_time_send_sum(legacy_rv_pair dry,legacy_rv_pair delay_return)
{
    return (legacy_rv_pair){(dry.a+delay_return.a)+delay_return.b,
                            (dry.b+delay_return.a)+delay_return.b};
}

float legacy_time_rv_ramp_tick(float ramp,int flag)
{return flag&&ramp<1.0f?ramp+0.0001f:ramp;}

legacy_rv_pair legacy_time_rv_mix(legacy_rv_pair post_er,legacy_rv_pair delay_return,
    legacy_rv_pair rv_return,float dry,float ramp)
{
    legacy_rv_pair y={post_er.a*dry+delay_return.a+rv_return.a*ramp,
                      post_er.b*dry+delay_return.b+rv_return.b*ramp};
    return y;
}

float legacy_time_up(float x,float step){return x<1.0f?x+step:x;}

float legacy_time_down(float x,float step){return x>0.0f?x-step:x;}

int legacy_time_normal_fade(float *input,float *tail,int enabled,int tail_off)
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

float legacy_rv_dry(unsigned v)
{float x=fminf(1.0f,(float)(127u-v)/64.0f);return x*x;}

float legacy_rv_wet(unsigned v)
{float x=fminf(1.0f,(float)v/63.0f);return .1f*x*x;}
