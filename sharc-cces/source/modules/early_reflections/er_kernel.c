/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "er_kernel.h"
#include <string.h>
#include "../common/legacy_dsp_utils.h"

const fx_u16 cp100fx_er_base_taps[30]={
    98,767,1226,1307,1530,1927,2210,2379,2724,2807,2930,3143,3248,3508,3638,
    543,862,1029,1593,1731,1852,2215,2229,2461,2676,2893,3010,3149,3431,3523
};

const fx_u8 cp100fx_er_weights[2][15]={
    {17,14,7,11,11,6,5,8,4,4,7,4,4,3,3},
    {15,13,12,6,10,6,8,5,5,4,4,4,4,6,3}
};

void cp100fx_er_set_scale(cp100fx_er_state *s,float scale)
{
    for (unsigned i=0;i<30;i++) s->taps[i]=(fx_u16)(cp100fx_er_base_taps[i]*scale);
}

void cp100fx_er_set_size(cp100fx_er_state *s,fx_u8 v)
{
    cp100fx_er_set_scale(s,0.3f+0.0002560605062f*(float)((unsigned)v*v));
}

float cp100fx_er_read(const cp100fx_er_state *s,unsigned offset)
{
    return s->ring[(s->cursor+offset)&16383u];
}

void cp100fx_er_write(cp100fx_er_state *s,unsigned offset,float x)
{
    s->ring[(s->cursor+offset)&16383u]=x;
}

cp100fx_er_pair cp100fx_er_core(cp100fx_er_state *s,float x)
{
    static const unsigned r[3]={16240,16320,16370}, w[3]={16137,16241,16321};
    const float g=89.0f/127.0f;
    for (unsigned i=0;i<3;i++) {
        x-=g*cp100fx_er_read(s,r[i]);
        cp100fx_er_write(s,w[i],x);
        x=x*g+cp100fx_er_read(s,r[i]);
    }
    cp100fx_er_write(s,2,x);
    float out[2];
    for (unsigned ch=0;ch<2;ch++) {
        float a=0;
        for (unsigned i=0;i<15;i++) a+=cp100fx_er_read(s,s->taps[15*ch+i])*(cp100fx_er_weights[ch][i]/127.0f);
        cp100fx_er_write(s,16377,a);
        a=a*(39.0f/127.0f)+cp100fx_er_read(s,ch?16375u:16372u)*(98.0f/127.0f);
        cp100fx_er_write(s,ch?16374u:16371u,a);
        a+=a;
        cp100fx_er_write(s,16377,a);
        out[ch]=a+a*(64.0f/127.0f);
    }
    s->cursor=(s->cursor-1u)&16383u;
    cp100fx_er_pair y={out[0],out[1]};
    return y;
}

cp100fx_er_pair cp100fx_er_tick(cp100fx_er_state *s,float x,float wet,int enabled)
{
    cp100fx_er_pair y=cp100fx_er_core(s,x);
    y.a=y.a*wet*s->ramp; y.b=y.b*wet*s->ramp;
    s->ramp=legacy_mod_ramp(s->ramp,enabled,0.001f,0.01f);
    return y;
}

float cp100fx_er_wet(fx_u8 v) { return v > 63u ? 1.0f : legacy_ctrl_square((float)v/63.0f); }

