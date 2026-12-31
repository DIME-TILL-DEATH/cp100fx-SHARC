#ifndef CP100FX_FILTER_HOT_H
#define CP100FX_FILTER_HOT_H
#include "legacy_dsp_utils.h"
/* Same grouping and state ordering as the frozen legacy reference; avoid
 * per-section calls and coefficient structs passed by value in hot EQ loops. */
static inline float cp100fx_df2_hot(legacy_df2_state *s,const legacy_biquad *c,float x)
{
    float w=(x+s->w2*c->a2)+s->w1*c->a1;
    float y=(s->w2*c->b2+s->w1*c->b1)+w*c->b0;
    s->w2=s->w1;s->w1=w;return y;
}
static inline float cp100fx_first_order_hot(legacy_first_order_state *s,const legacy_first_order_coeff *c,float x)
{
    const float y=c->b0*x+c->b1*s->x1+c->a1*s->y1;
    s->x1=x;s->y1=y;return y;
}
/* Independent L/R histories, one coefficient traversal. Keep each channel's
 * multiplication and addition grouping identical to the scalar primitive.
 * No SIMD mode changes or alignment assumptions. */
static inline void cp100fx_df2_pair_hot(legacy_df2_state *l,legacy_df2_state *r,
    const legacy_biquad *c,float *x,float *y)
{
    const float l2=l->w2,l1=l->w1,r2=r->w2,r1=r->w1;
    const float a2=c->a2,a1=c->a1,b2=c->b2,b1=c->b1,b0=c->b0;
    float wl=(*x+l2*a2)+l1*a1;
    float wr=(*y+r2*a2)+r1*a1;
    *x=(l2*b2+l1*b1)+wl*b0;
    *y=(r2*b2+r1*b1)+wr*b0;
    l->w2=l1;l->w1=wl;r->w2=r1;r->w1=wr;
}
static inline void cp100fx_first_order_pair_hot(legacy_first_order_state *l,
    legacy_first_order_state *r,const legacy_first_order_coeff *c,float *x,float *y)
{
    const float a=*x,b=*y,b0=c->b0,b1=c->b1,a1=c->a1;
    float al=b0*a+b1*l->x1+a1*l->y1;
    float br=b0*b+b1*r->x1+a1*r->y1;
    l->x1=a;l->y1=al;r->x1=b;r->y1=br;*x=al;*y=br;
}
#endif
