#ifndef LEGACY_MASTER_PRESENCE_H
#define LEGACY_MASTER_PRESENCE_H
#include "legacy_eq_port.h"

/* Original parameter windows checked; coefficients use the source-assisted
 * RBJ helpers, not an instruction-exact port of the firmware math library.
 * Explicit stage calls avoid claiming unresolved alternate-route placement. */
typedef struct {legacy_biquad band[3];float gain_db[3],mid_hz;uint16_t frequency_wire;int pending,enabled;} legacy_master_controls;
typedef struct {legacy_df2_state band[3];} legacy_master_state;
typedef struct {legacy_biquad shelf;float gain_db;} legacy_presence_controls;
typedef struct {legacy_df2_state shelf;} legacy_presence_state;

static inline void legacy_master_recalc(legacy_master_controls *c,unsigned i)
{
    if(i==0)c->band[i]=legacy_shelf(c->gain_db[i],120.0f,.71f,0);
    else if(i==1)c->band[i]=legacy_peaking(c->gain_db[i],c->mid_hz,.71f);
    else c->band[i]=legacy_shelf(c->gain_db[i],7000.0f,.71f,1);
}
static inline int legacy_master_init(legacy_master_controls *c,float mid_hz)
{
    if(!(mid_hz>0&&mid_hz<24000))return 0;
    *c=(legacy_master_controls){0};c->mid_hz=mid_hz;
    for(unsigned i=0;i<3;i++)legacy_master_recalc(c,i);
    return 1;
}
/* ID9 positions 8/9/10/11. Position10 consumes high then low byte.
 * Invalid completed frequency is consumed but leaves valid coefficients
 * intact (reference safety policy, not original parameter validation). */
static inline int legacy_master_set(legacy_master_controls *c,unsigned pos,uint8_t v)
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
static inline float legacy_master_process(legacy_master_state *s,const legacy_master_controls *c,float x)
{return c->enabled?legacy_df2_cascade(s->band,c->band,3,x):x;}
/* ID9 pos7. Presence is a separate shelf, not the high Master band. */
static inline int legacy_presence_set(legacy_presence_controls *c,uint8_t v)
{
    if(v>127)return 0;
    c->gain_db=(float)v*.244094491f;
    c->shelf=legacy_shelf(c->gain_db,6000.0f,.3f,1);return 1;
}
static inline float legacy_presence_process(legacy_presence_state *s,const legacy_presence_controls *c,int selected,float x)
{return selected?legacy_df2_tick(&s->shelf,c->shelf,x):x;}
#endif
