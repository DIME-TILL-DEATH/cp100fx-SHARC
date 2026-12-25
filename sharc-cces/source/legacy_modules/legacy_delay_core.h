#ifndef LEGACY_DELAY_CORE_H
#define LEGACY_DELAY_CORE_H

#include "legacy_filter_dynamics.h"
#include <stdint.h>
#include <string.h>

/* Research-only MONO Delay sample core, nominal 24 kHz. See
 * docs/legacy_firmware/delay-core-reconstruction.md.
 * Intentional owner-approved correction: HPF -> LPF in feedback.
 * Original overwrite behavior is available ONLY for LDR regression.
 * Explicit modulation position and control values: startup, phase table,
 * command concurrency and bypass/tail wrapper are separate concerns.
 */
#define LEGACY_DELAY_RING_WORDS 65536u
#define LEGACY_DELAY_MAX_PERIOD 65520u

/* SW12703C/127075 use 48000 = 2*24000, not the 48 kHz
 * modulation effects' 96000 literal. Legacy reciprocal approximation
 * is replaced by ordinary division in this algebraic reference. */
static inline legacy_first_order_coeff legacy_delay_filter_coeff(float cutoff, int highpass)
{
    const float w=6.283185307f*cutoff;
    const float inv=1.0f/(48000.0f+w);
    const float b=(highpass?48000.0f:w)*inv;
    legacy_first_order_coeff c={b,highpass?-b:b,(48000.0f-w)*inv};
    return c;
}

typedef struct {
    float ring[LEGACY_DELAY_RING_WORDS];
    uint32_t forward, reverse;
    legacy_first_order_state hp, lp;
} legacy_delay_state;

typedef struct {
    uint32_t period, second_offset;
    float feedback, input_gain, second_gain;
    float pan1_a, pan1_b, pan2_a, pan2_b;
    legacy_first_order_coeff hp, lp;
    int reverse_mode, hp_enabled, lp_enabled;
} legacy_delay_controls;

typedef struct {
    float reverse_sample, first, second, feedback_sample, a, b, written;
} legacy_delay_result;

/* Valid caller state: 24 <= period <= 65520, forward < 65536,
 * reverse < period, second_offset <= period, fraction in [0,1].
 * A forward cursor outside the current period after time shrink is allowed:
 * original writes that physical cell and wraps on the next tick.
 */
static inline float legacy_delay_read_pair(const legacy_delay_state *s,
    uint32_t period, uint32_t position, float fraction)
{
    const uint32_t i=position%period;
    const uint32_t j=(i+1u==period)?0u:i+1u;
    return s->ring[i]*(1.0f-fraction)+s->ring[j]*fraction;
}

static inline float legacy_delay_reverse_sample(const legacy_delay_state *s,
    uint32_t period)
{
    const uint32_t r=s->reverse, w=s->forward;
    const uint32_t gap=w>r?w-r:r-w;
    float y=s->ring[r];
    if(gap<=128u) y*=((float)gap)*(1.0f/128.0f);
    if(r<128u) y*=((float)r)*(1.0f/127.0f);
    /* Preserve unsigned N-128 comparison on original short periods. */
    if(r>period-128u) y*=((float)(period-r))*(1.0f/128.0f);
    return y;
}

static inline float legacy_delay_feedback_original(legacy_delay_state *s,
    const legacy_delay_controls *c, float forward, float selected)
{
    float y=forward;
    if(c->hp_enabled) y=legacy_first_order_tick(&s->hp,c->hp,selected);
    if(c->lp_enabled) y=legacy_first_order_tick(&s->lp,c->lp,selected);
    return y;
}

static inline float legacy_delay_feedback_corrected(legacy_delay_state *s,
    const legacy_delay_controls *c, float forward, float selected)
{
    /* Preserve original no-filter and single-filter behavior. Only when
     * both are on does LPF consume the HPF output rather than raw selected.
     */
    float y=forward;
    if(c->hp_enabled) y=legacy_first_order_tick(&s->hp,c->hp,selected);
    if(c->lp_enabled)
        y=legacy_first_order_tick(&s->lp,c->lp,c->hp_enabled?y:selected);
    return y;
}

static inline legacy_delay_result legacy_delay_core_impl(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction,
    int original_overwrite)
{
    legacy_delay_result out;
    const uint32_t n=c->period;
    out.reverse_sample=legacy_delay_reverse_sample(s,n);
    const float forward=legacy_delay_read_pair(s,n,position,fraction);
    out.first=c->reverse_mode?out.reverse_sample:forward;
    out.feedback_sample=original_overwrite?
        legacy_delay_feedback_original(s,c,forward,out.first):
        legacy_delay_feedback_corrected(s,c,forward,out.first);
    out.second=legacy_delay_read_pair(s,n,(position%n)+c->second_offset,fraction);
    if(c->second_offset==0u || c->second_offset==n) out.second=0.0f;
    out.a=out.first*c->pan1_a+(out.second*c->pan2_a)*c->second_gain;
    out.b=out.first*c->pan1_b+(out.second*c->pan2_b)*c->second_gain;
    out.written=x*c->input_gain+out.feedback_sample*c->feedback;
    s->ring[s->forward]=out.written;
    if(++s->forward>=n) s->forward=0;
    if(s->reverse==0u) s->reverse=n;
    --s->reverse;
    return out;
}

/* Corrected version is the ordinary entry point. */
static inline legacy_delay_result legacy_delay_core_tick(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction)
{
    return legacy_delay_core_impl(s,c,x,position,fraction,0);
}

/* Diagnostic only; intentionally reproduces the defect in old MONO LDR. */
static inline legacy_delay_result legacy_delay_core_tick_original(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction)
{
    return legacy_delay_core_impl(s,c,x,position,fraction,1);
}

#endif
