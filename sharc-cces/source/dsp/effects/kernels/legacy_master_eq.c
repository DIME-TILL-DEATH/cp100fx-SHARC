/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_master_eq.h"
#include <string.h>


void legacy_master_recalc(legacy_master_controls *c,unsigned i)
{
    if(i==0)c->band[i]=legacy_shelf(c->gain_db[i],120.0f,.71f,0);
    else if(i==1)c->band[i]=legacy_peaking(c->gain_db[i],c->mid_hz,.71f);
    else c->band[i]=legacy_shelf(c->gain_db[i],7000.0f,.71f,1);
}

int legacy_master_init(legacy_master_controls *c,float mid_hz)
{
    if(!(mid_hz>0&&mid_hz<24000))return 0;
    *c=(legacy_master_controls){0};c->mid_hz=mid_hz;
    for(unsigned i=0;i<3;i++)legacy_master_recalc(c,i);
    return 1;
}

int legacy_master_set(legacy_master_controls *c,unsigned pos,uint8_t v)
{
    unsigned i;
    if(pos==10){
        if(!c->pending){c->frequency_wire=(uint16_t)((uint16_t)v<<8);c->pending=1;return 1;}
        c->frequency_wire|=v;c->pending=0;
        if(!c->frequency_wire||c->frequency_wire>=24000)return 0;
        c->mid_hz=(float)c->frequency_wire;legacy_master_recalc(c,1);return 1;
    }
    if(v>127)return 0;
    if(pos==8)i=0;else if(pos==9)i=1;else if(pos==11)i=2;else return 0;
    c->gain_db[i]=(float)v-24.0f;legacy_master_recalc(c,i);return 1;
}

float legacy_master_process(legacy_master_state *s,const legacy_master_controls *c,float x)
{return c->enabled?legacy_df2_cascade(s->band,c->band,3,x):x;}
