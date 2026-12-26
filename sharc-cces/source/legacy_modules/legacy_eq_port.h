#ifndef LEGACY_EQ_PORT_H
#define LEGACY_EQ_PORT_H
#include "legacy_biquad_dynamics.h"
#include "legacy_filter_dynamics.h"
#include "legacy_remaining_controls.h"

/* Original shared cascade SW12540D..125423. Stored states are w[n-2],
 * w[n-1]; coefficient words are b2,b1,b0,signed a2,signed a1.
 * Keep arithmetic grouping; compile reference without reassociation/FMA. */
typedef struct {float w2,w1;} legacy_df2_state;
static inline float legacy_df2_tick(legacy_df2_state *s,legacy_biquad c,float x)
{
    float w=(x+s->w2*c.a2)+s->w1*c.a1;
    float y=(s->w2*c.b2+s->w1*c.b1)+w*c.b0;
    s->w2=s->w1;s->w1=w;return y;
}
static inline float legacy_df2_cascade(legacy_df2_state *s,const legacy_biquad *c,unsigned n,float x)
{
    for(unsigned i=0;i<n;i++)x=legacy_df2_tick(&s[i],c[i],x);
    return x;
}
typedef struct {
    legacy_biquad band[5];
    float gain_db[5],hz[5],q[5];
    legacy_first_order_coeff hp,lp;
    int pre,enabled;
} legacy_eq_controls;
typedef struct {legacy_df2_state band[5];legacy_first_order_state hp,lp;} legacy_eq_state;
/* Safe reference initialization, not original cold-start default preset. */
static inline void legacy_eq_init(legacy_eq_controls *c)
{
    *c=(legacy_eq_controls){0};
    for(unsigned i=0;i<5;i++){
        c->hz[i]=(float)legacy_eq_frequency(i,0);c->q[i]=legacy_eq_q(0);
        c->band[i]=legacy_peaking(0,c->hz[i],c->q[i]);
    }
    c->hp=legacy_first_order(20,1);c->lp=legacy_first_order(20000,0);
}
static inline void legacy_eq_recalc(legacy_eq_controls *c,unsigned i)
{c->band[i]=legacy_peaking(c->gain_db[i],c->hz[i],c->q[i]);}
/* ID9 parametric gain/cuts/placement only. Presence and Master are separate
 * stages; deliberately reject their positions here. */
static inline int legacy_eq_set(legacy_eq_controls *c,unsigned pos,uint8_t v)
{
    if(pos<5){if(v>30)return 0;c->gain_db[pos]=(float)v-15;legacy_eq_recalc(c,pos);return 1;}
    if(pos==5&&v<=127){c->hp=legacy_first_order(legacy_mod_hpf_argument(v),1);return 1;}
    if(pos==6&&v<=127){c->lp=legacy_first_order(legacy_eq_lpf_argument(v),0);return 1;}
    if(pos==12&&v<=1){c->pre=v;return 1;}
    return 0;
}
/* ID22 frequency and Q signed byte. Reject nonphysical arguments; this is
 * an explicit reference API policy, not evidence of original validation. */
static inline int legacy_eq_set_band(legacy_eq_controls *c,unsigned pos,uint8_t wire)
{
    int v=wire<128?(int)wire:(int)wire-256;
    if(pos<5){float hz=(float)legacy_eq_frequency(pos,(int8_t)v);if(hz<=0||hz>=24000)return 0;c->hz[pos]=hz;}
    else if(pos<10){float q=legacy_eq_q((int8_t)v);if(q<=0)return 0;c->q[pos-5]=q;}
    else return 0;
    legacy_eq_recalc(c,pos%5);return 1;
}
/* MONO ordinary route: pre selector moves ONLY the five bands. The two
 * first-order cuts remain after cabinet/master. Post band and both cut
 * histories advance even if the EQ output is bypassed. */
static inline float legacy_eq_pre(legacy_eq_state *s,const legacy_eq_controls *c,float x)
{return c->enabled&&c->pre?legacy_df2_cascade(s->band,c->band,5,x):x;}
static inline float legacy_eq_post(legacy_eq_state *s,const legacy_eq_controls *c,float x)
{
    float y=legacy_first_order_tick(&s->hp,c->hp,x);
    if(!c->pre)y=legacy_df2_cascade(s->band,c->band,5,y);
    y=legacy_first_order_tick(&s->lp,c->lp,y);
    return c->enabled?y:x;
}
#endif
