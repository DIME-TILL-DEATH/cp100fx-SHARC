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
#endif
