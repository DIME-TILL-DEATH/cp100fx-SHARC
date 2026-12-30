#ifndef LEGACY_DELAY_H
#define LEGACY_DELAY_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_dsp_utils.h"
#include "legacy_time_common.h"

/* Research-only MONO Delay sample core, nominal 24 kHz. See
 * docs/legacy_firmware/delay-core-reconstruction.md.
 * Intentional owner-approved correction: HPF -> LPF in feedback.
 * Original overwrite behavior is available ONLY for LDR regression.
 * Explicit modulation position and control values: startup, phase table,
 * command concurrency and bypass/tail wrapper are separate concerns.
 */
#define LEGACY_DELAY_RING_WORDS 65536u

#define LEGACY_DELAY_MAX_PERIOD 65520u

#define LEGACY_DELAY_SINE_WORDS 65536u

/* Algebraic control reference for MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * See docs/legacy_firmware/delay-reconstruction.md. Valid UI inputs: 0..127.
 * Not a full effect, not bit-exact to legacy pow/div helpers, not in production.
 */
typedef struct {
    float a;
    float b;
} legacy_delay_pan_t;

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


float legacy_delay_square(float x);

float legacy_delay_wet1(uint8_t v);

float legacy_delay_feedback(uint8_t v);

float legacy_delay_wet2(uint8_t v);

legacy_delay_pan_t legacy_delay_pan(uint8_t v);

/* Nominal frequency arguments to the legacy coefficient helpers, not measured
 * cutoff frequencies. Zero bypasses the associated filter in the DSP path.
 */
float legacy_delay_lpf_argument(uint8_t v);

float legacy_delay_hpf_argument(uint8_t v);

float legacy_delay_modulation_amount(uint8_t v);

float legacy_delay_modulation_step(uint8_t v);

/* Time after both wire bytes have arrived (high byte first). No clamping;
 * intended MCU range 1..2730 ms. One foreground delay tick per two 48k frames.
 */
uint32_t legacy_delay_time_ticks(uint16_t ms);

uint32_t legacy_delay_tap_reload(uint16_t ms);

/* SW12703C/127075 use 48000 = 2*24000, not the 48 kHz
 * modulation effects' 96000 literal. Legacy reciprocal approximation
 * is replaced by ordinary division in this algebraic reference. */
legacy_first_order_coeff legacy_delay_filter_coeff(float cutoff, int highpass);

/* Valid caller state: 24 <= period <= 65520, forward < 65536,
 * reverse < period, second_offset <= period, fraction in [0,1].
 * A forward cursor outside the current period after time shrink is allowed:
 * original writes that physical cell and wraps on the next tick.
 */
float legacy_delay_read_pair(const legacy_delay_state *s,
    uint32_t period, uint32_t position, float fraction);

float legacy_delay_reverse_sample(const legacy_delay_state *s,
    uint32_t period);


float legacy_delay_feedback_corrected(legacy_delay_state *s,
    const legacy_delay_controls *c, float forward, float selected);


/* Corrected version is the ordinary entry point. */
legacy_delay_result legacy_delay_core_tick(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction);



/* Second tap offset in half-rate samples. */
unsigned legacy_delay_offset_ticks(unsigned period,unsigned v);
#endif
