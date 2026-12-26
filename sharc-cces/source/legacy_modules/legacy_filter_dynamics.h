#ifndef LEGACY_FILTER_DYNAMICS_H
#define LEGACY_FILTER_DYNAMICS_H

#include <math.h>
#include <stdint.h>

/* Source-assisted MONO reconstruction, not bit-exact target code.
 * See docs/legacy_firmware/ultima-cross-reference.md for LDR anchors.
 * 96000 is the original literal, NOT a tunable sample-rate argument.
 */
typedef struct { float b0, b1, a1; } legacy_first_order_coeff;
typedef struct { float x1, y1; } legacy_first_order_state;

static inline legacy_first_order_coeff legacy_first_order(float cutoff, int highpass)
{
    const float w = 6.283185307f * cutoff;
    const float inv = 1.0f / (96000.0f + w);
    const float b = (highpass ? 96000.0f : w) * inv;
    legacy_first_order_coeff c = {b, highpass ? -b : b, (96000.0f-w)*inv};
    return c;
}

static inline float legacy_first_order_tick(legacy_first_order_state *s,
    legacy_first_order_coeff c, float x)
{
    const float y = c.b0*x + c.b1*s->x1 + c.a1*s->y1;
    s->x1=x;
    s->y1=y;
    return y;
}

/* Compressor 126CE2/126D0D/126D31, input unsigned 0..127.
 * Position 4 named KNEE by CP100FX MCU produces a release coefficient.
 * Host expf is an algebraic substitute for the legacy exp helper.
 */
static inline float legacy_comp_makeup_ratio(uint8_t v)
{
    return 7.0f + (120.0f/127.0f)*(float)v;
}
static inline float legacy_comp_slope(uint8_t v)
{
    return (127.0f-(float)v)/127.0f;
}
static inline float legacy_comp_attack_coeff(uint8_t v)
{
    return expf(-1000.0f/(48000.0f*(0.5f+(17.0f/127.0f)*(float)v)));
}
static inline float legacy_comp_release_coeff(uint8_t v)
{
    return expf(-1000.0f/(48000.0f*(100.0f+(1000.0f/127.0f)*(float)v)));
}

/* Gate 126DDD / 126E83: explicit model of the four observed states.
 * The non-monotone detector resets on a non-increasing magnitude.
 * Stage7P: restricted original instruction window checked (720 states).
 * Reopen after decrement may leave negative gain; intentionally preserved.
 */
typedef enum { LEGACY_GATE_CLOSED=1, LEGACY_GATE_OPENING=2,
    LEGACY_GATE_OPEN=3, LEGACY_GATE_CLOSING=4 } legacy_gate_mode;
typedef struct { float envelope, gain; legacy_gate_mode mode; } legacy_gate_state;
typedef struct { float threshold, attack, decay; } legacy_gate_coeff;

static inline legacy_gate_coeff legacy_gate_coefficients(int threshold_db,
    unsigned attack_ms, unsigned decay_ms)
{
    legacy_gate_coeff c = {expf(0.1151292546497022f*(float)threshold_db),
        1000.0f/(48000.0f*(float)attack_ms),
        1000.0f/(48000.0f*(float)decay_ms)};
    return c;
}
static inline float legacy_gate_tick(legacy_gate_state *s, legacy_gate_coeff c, float x)
{
    const float a = fabsf(x);
    s->envelope = a > s->envelope ? a : 0.0f;
    switch (s->mode) {
    case LEGACY_GATE_CLOSED:
        if (s->envelope >= c.threshold) s->mode=LEGACY_GATE_OPENING;
        break;
    case LEGACY_GATE_OPENING:
        s->gain += c.attack;
        if (s->gain >= 1.0f) { s->gain=1.0f; s->mode=LEGACY_GATE_OPEN; }
        break;
    case LEGACY_GATE_OPEN:
        if (s->envelope < c.threshold) s->mode=LEGACY_GATE_CLOSING;
        break;
    case LEGACY_GATE_CLOSING:
        s->gain -= c.decay;
        if (s->envelope >= c.threshold) s->mode=LEGACY_GATE_OPENING;
        else if (s->gain <= 0.0f) { s->gain=0.0f; s->mode=LEGACY_GATE_CLOSED; }
        break;
    }
    return s->gain;
}
#endif
