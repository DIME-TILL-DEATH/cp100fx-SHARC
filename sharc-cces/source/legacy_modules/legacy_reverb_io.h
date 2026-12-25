#ifndef LEGACY_REVERB_IO_H
#define LEGACY_REVERB_IO_H
#include "legacy_reverb_core.h"

/* Verified independent outer windows; not the complete enable/tail wrapper.
 * PreDelay before either core. Caller supplies valid cursor and gains. */
#define LEGACY_RV_PRE_WORDS 16384u
typedef struct { float ring[LEGACY_RV_PRE_WORDS]; unsigned cursor; } legacy_rv_pre_state;
static inline unsigned legacy_rv_predelay_ticks(uint8_t v)
{ return 129u*v; }
static inline float legacy_rv_pre_tick(legacy_rv_pre_state *s,float x,unsigned delay,float size_gain,float input_fade)
{
    s->ring[s->cursor]=x+x;
    float y=s->ring[(s->cursor+delay)&16383u]*size_gain;
    s->cursor=(s->cursor-1u)&16383u;
    return y*input_fade;
}
/* Types1..6: call AFTER core, unlike Default's internal phase advance. */
static inline void legacy_rv_post_tick(legacy_rv_state *s,legacy_rv_controls *c,float phase_step)
{
    c->phase+=phase_step;if(c->phase>2.0f)c->phase=0.0f;
    legacy_rv_advance(s);
}
#endif
