#include "../dsp_fx.h"
#if CP100FX_FX_SLOTS
/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_eq.h"
#include <string.h>


void legacy_eq_init(legacy_eq_controls *c)
{
    *c=(legacy_eq_controls){0};
    for(unsigned i=0;i<5;i++){
        c->hz[i]=(float)legacy_eq_frequency(i,0);c->q[i]=legacy_eq_q(0);
        c->band[i]=legacy_peaking(0,c->hz[i],c->q[i]);
    }
    c->hp=legacy_first_order(20,1);c->lp=legacy_first_order(20000,0);
}

void legacy_eq_recalc(legacy_eq_controls *c,unsigned i)
{c->band[i]=legacy_peaking(c->gain_db[i],c->hz[i],c->q[i]);}

int legacy_eq_set(legacy_eq_controls *c,unsigned pos,uint8_t v)
{
    if(pos<5){if(v>30)return 0;c->gain_db[pos]=(float)v-15;legacy_eq_recalc(c,pos);return 1;}
    if(pos==5&&v<=127){c->hp=legacy_first_order(legacy_mod_hpf_argument(v),1);return 1;}
    if(pos==6&&v<=127){c->lp=legacy_first_order(legacy_eq_lpf_argument(v),0);return 1;}
    if(pos==12&&v<=1){c->pre=v;return 1;}
    return 0;
}

int legacy_eq_set_band(legacy_eq_controls *c,unsigned pos,uint8_t wire)
{
    int v=wire<128?(int)wire:(int)wire-256;
    if(pos<5){float hz=(float)legacy_eq_frequency(pos,(int8_t)v);if(hz<=0||hz>=24000)return 0;c->hz[pos]=hz;}
    else if(pos<10){float q=legacy_eq_q((int8_t)v);if(q<=0)return 0;c->q[pos-5]=q;}
    else return 0;
    legacy_eq_recalc(c,pos%5);return 1;
}

float legacy_eq_pre(legacy_eq_state *s,const legacy_eq_controls *c,float x)
{return c->enabled&&c->pre?legacy_df2_cascade(s->band,c->band,5,x):x;}

float legacy_eq_post(legacy_eq_state *s,const legacy_eq_controls *c,float x)
{
    float y=legacy_first_order_tick(&s->hp,c->hp,x);
    if(!c->pre)y=legacy_df2_cascade(s->band,c->band,5,y);
    y=legacy_first_order_tick(&s->lp,c->lp,y);
    return c->enabled?y:x;
}

float legacy_eq_lpf_argument(uint8_t v) { return 1000.0f+19000.0f*legacy_ctrl_square((127.0f-v)/127.0f); }

int legacy_eq_frequency(unsigned band, int8_t offset)
{
    static const int base[5] = {120,360,800,2000,6000};
    static const int step[5] = {1,1,2,10,50};
    return base[band]+step[band]*(int)offset;
}

float legacy_eq_q(int8_t offset)
{
    return offset <= 30 ? 0.7f+0.01f*(float)offset : 0.1f*((float)offset-20.0f);
}

#else
typedef int legacy_eq_disabled;
#endif
