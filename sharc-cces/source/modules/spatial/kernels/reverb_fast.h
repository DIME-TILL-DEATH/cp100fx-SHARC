#ifndef FX_REVERB_FAST_H
#define FX_REVERB_FAST_H
#include "reverb_common.h"
#include "../fx_tail.h"
/* Exact fixed point, not a tolerance or a snap to the target. */
static inline int reverb_settled(float x,float target)
{
    union {float f;uint32_t u;} a,b;
    a.f=x;b.f=fx_approach(x,target);return a.u==b.u;
}
static inline int reverb_coeff_settled(legacy_first_order_coeff a,legacy_first_order_coeff b)
{return reverb_settled(a.b0,b.b0)&&reverb_settled(a.b1,b.b1)&&reverb_settled(a.a1,b.a1);}
static inline int reverb_enabled_settled(const fx_tail *q,float dry)
{return q->enabled&&q->excited&&q->send==1.f&&q->wet==1.f&&q->dry==dry;}
/* Preserve oldest-to-newest summation independently in both channels.
 * Normal stereo return advances both cursors together. Keep the general
 * path for unequal cursors; no state layout or coefficient order change. */
static inline legacy_rv_pair reverb_fir_pair(legacy_time_fir *a,legacy_time_fir *b,legacy_rv_pair x)
{
    return cp100fx_er_fir_pair(a,b,x.a,x.b);
}
static inline legacy_rv_pair reverb_return_pair(legacy_time_return *s,legacy_rv_pair x)
{
    x.a=legacy_first_order_tick(&s->a.hp,s->hp,x.a);
    x.a=legacy_first_order_tick(&s->a.lp,s->lp,x.a);
    x.b=legacy_first_order_tick(&s->b.hp,s->hp,x.b);
    x.b=legacy_first_order_tick(&s->b.lp,s->lp,x.b);
    return reverb_fir_pair(&s->a.fir,&s->b.fir,x);
}
#endif
