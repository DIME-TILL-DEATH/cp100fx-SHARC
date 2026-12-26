#ifndef LEGACY_NOISE_GATE_H
#define LEGACY_NOISE_GATE_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>


/* Gate 126DDD / 126E83: explicit model of the four observed states.
 * The non-monotone detector resets on a non-increasing magnitude.
 * Stage7P: restricted original instruction window checked (720 states).
 * Reopen after decrement may leave negative gain; intentionally preserved.
 */
typedef enum { LEGACY_GATE_CLOSED=1, LEGACY_GATE_OPENING=2,
    LEGACY_GATE_OPEN=3, LEGACY_GATE_CLOSING=4 } legacy_gate_mode;

typedef struct { float envelope, gain; legacy_gate_mode mode; } legacy_gate_state;

typedef struct { float threshold, attack, decay; } legacy_gate_coeff;

/* Research-only ID28/29 adapters. Existing mathematical kernels are shared.
 * Preset values are explicit inputs, not invented original power-on defaults.
 * Gate detector advances even when its application is bypassed in MONO.
 * Legacy reopening may leave a negative gain for one frame; retain it here. */
void legacy_gate_reset(legacy_gate_state *s);

int legacy_gate_set(legacy_gate_coeff *c,unsigned pos,uint8_t v);

float legacy_gate_apply(float x,float gain,int enabled);

float legacy_gate_process(legacy_gate_state *s,legacy_gate_coeff c,float x,int enabled);

legacy_gate_coeff legacy_gate_coefficients(int threshold_db,
    unsigned attack_ms, unsigned decay_ms);

float legacy_gate_tick(legacy_gate_state *s, legacy_gate_coeff c, float x);

float legacy_gate_threshold_argument(uint8_t v);

unsigned legacy_gate_attack_control(uint8_t v);

unsigned legacy_gate_decay_control(uint8_t v);
#endif
