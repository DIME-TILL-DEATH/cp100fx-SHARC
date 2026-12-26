/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_early_reflections.h"
#include <string.h>
#include "legacy_delay.h"
#include "legacy_dsp_utils.h"

const uint16_t legacy_er_base_taps[30]={
    98,767,1226,1307,1530,1927,2210,2379,2724,2807,2930,3143,3248,3508,3638,
    543,862,1029,1593,1731,1852,2215,2229,2461,2676,2893,3010,3149,3431,3523
};

const uint8_t legacy_er_weights[2][15]={
    {17,14,7,11,11,6,5,8,4,4,7,4,4,3,3},
    {15,13,12,6,10,6,8,5,5,4,4,4,4,6,3}
};

void legacy_er_set_scale(legacy_er_state *s,float scale)
{
    for (unsigned i=0;i<30;i++) s->taps[i]=(uint16_t)(legacy_er_base_taps[i]*scale);
}

void legacy_er_set_size(legacy_er_state *s,uint8_t v)
{
    legacy_er_set_scale(s,0.3f+0.0002560605062f*(float)((unsigned)v*v));
}

float legacy_er_read(const legacy_er_state *s,unsigned offset)
{
    return s->ring[(s->cursor+offset)&16383u];
}

void legacy_er_write(legacy_er_state *s,unsigned offset,float x)
{
    s->ring[(s->cursor+offset)&16383u]=x;
}

legacy_er_pair legacy_er_core(legacy_er_state *s,float x)
{
    static const unsigned r[3]={16240,16320,16370}, w[3]={16137,16241,16321};
    const float g=89.0f/127.0f;
    for (unsigned i=0;i<3;i++) {
        x-=g*legacy_er_read(s,r[i]);
        legacy_er_write(s,w[i],x);
        x=x*g+legacy_er_read(s,r[i]);
    }
    legacy_er_write(s,2,x);
    float out[2];
    for (unsigned ch=0;ch<2;ch++) {
        float a=0;
        for (unsigned i=0;i<15;i++) a+=legacy_er_read(s,s->taps[15*ch+i])*(legacy_er_weights[ch][i]/127.0f);
        legacy_er_write(s,16377,a);
        a=a*(39.0f/127.0f)+legacy_er_read(s,ch?16375u:16372u)*(98.0f/127.0f);
        legacy_er_write(s,ch?16374u:16371u,a);
        a+=a;
        legacy_er_write(s,16377,a);
        out[ch]=a+a*(64.0f/127.0f);
    }
    s->cursor=(s->cursor-1u)&16383u;
    legacy_er_pair y={out[0],out[1]};
    return y;
}

legacy_er_pair legacy_er_tick(legacy_er_state *s,float x,float wet,int enabled)
{
    legacy_er_pair y=legacy_er_core(s,x);
    y.a=y.a*wet*s->ramp; y.b=y.b*wet*s->ramp;
    s->ramp=legacy_mod_ramp(s->ramp,enabled,0.001f,0.01f);
    return y;
}

float legacy_early_wet(uint8_t v) { return v > 63u ? 1.0f : legacy_ctrl_square((float)v/63.0f); }

int legacy_er_port_set(legacy_er_port *p,unsigned pos,uint8_t v)
{
    if(v>127u)return 0;
    switch(pos){
    case 0:p->mix=v;p->wet=legacy_delay_wet1(v);break;
    case 1:legacy_er_set_size(&p->dsp,v);break;
    default:return 0;
    }
    return 1;
}

void legacy_er_port_capture(legacy_er_port *p,unsigned parity,legacy_rv_pair post_dl_dry,legacy_rv_pair delay_return)
{legacy_time_capture(&p->io,parity,legacy_time_send_sum(post_dl_dry,delay_return));}

void legacy_er_port_foreground(legacy_er_port *p)
{
    if(!p->enabled){p->io.published=(legacy_rv_pair){0,0};return;}
    legacy_er_pair y=legacy_er_tick(&p->dsp,p->io.send.a,p->wet,1);
    p->io.published=(legacy_rv_pair){y.a,y.b};
}

legacy_rv_pair legacy_er_port_return48(legacy_er_port *p)
{
    return (legacy_rv_pair){legacy_time_fir_tick(&p->fir_a,p->io.published.a),
                            legacy_time_fir_tick(&p->fir_b,p->io.published.b)};
}

float legacy_er_port_dry(const legacy_er_port *p)
{return p->enabled?legacy_rv_dry(p->mix):1.0f;}

legacy_rv_pair legacy_er_port_mix(const legacy_er_port *p,legacy_rv_pair dry,legacy_rv_pair er_return)
{
    float g=legacy_er_port_dry(p);
    return (legacy_rv_pair){dry.a*g+er_return.a,dry.b*g+er_return.b};
}
