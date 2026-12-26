/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_power_amp.h"
#include <string.h>
#include "legacy_dsp_utils.h"

float legacy_amp_clip(float x)
{
    float a=fabsf(x);
    if(a<0.1618f) a*=4.294115f;
    else { float d=a-0.11f; a=0.81f*(d/(fabsf(d)+0.033f))+0.2f; }
    return copysignf(a,x);
}

int legacy_amp_set(legacy_amp_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    if(pos==0){c->master=legacy_amp_master(v);c->compensation=legacy_amp_master_compensation(v);return 1;}
    if(pos==2){c->level=legacy_amp_level(v);return 1;}
    return 0;
}

float legacy_amp_route(legacy_fir_latches *s,const legacy_amp_controls *c,float x,float amp_return)
{
    if(!c->enabled)return x; /* original input latch holds */
    s->amp_input=(legacy_amp_clip(x*c->master)*c->level)*c->compensation;
    return c->flat?s->amp_input:amp_return;
}

int legacy_amp_select_bank(float active[1024],const float *banks,unsigned type,int *flat)
{
    if(type>22)return 0;
    *flat=type==8;
    if(*flat)return 1;
    if(!banks)return 0;
    const float *src=banks+(type-(type>8))*1024u;
    if(type==2||type==3)for(unsigned i=0;i<1024;i++)active[i]=src[i]*1.5f;
    else for(unsigned i=0;i<1024;i++)active[i]=src[i];
    return 1;
}

float legacy_amp_master(uint8_t v) { return 0.23287685215473175f+3.0f*legacy_ctrl_volume(v); }

float legacy_amp_level(uint8_t v) { return 0.2f+0.8f*legacy_ctrl_n(v); }

float legacy_amp_master_compensation(uint8_t v) { return 0.3f+0.7f*legacy_ctrl_square((127.0f-v)/127.0f); }
