#ifndef LEGACY_FLANGER_H
#define LEGACY_FLANGER_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include "fx_types.h"
#include <math.h>
#include "legacy_dsp_utils.h"

typedef struct {
    float ring[2048], phase, feedback_sample, ramp;
    unsigned cursor;
    legacy_first_order_state hpf;
} legacy_flanger_state;

/* Research ports for original mono FL/PH. Caller initializes state and
 * valid coefficients, supplies normalized 65536-float sine table for FL,
 * and decides whether and where the core is invoked (original ISR routes).
 * LED/PWM and preset-transition handlers are deliberately outside. */
typedef struct {
    legacy_first_order_coeff hp;
    float step,width,feedback,dry,wet;
    unsigned delay;
    int sine,enabled;
} legacy_flanger_controls;

typedef struct {
    legacy_flanger_state dsp;
    legacy_flanger_controls c;
} legacy_flanger_port;

/* The supplied sine table has 65536 normalized entries. Triangle needs no table.
 * Parameters are already-converted state values, valid nonnegative width/delay.
 */
float legacy_flanger_tick(legacy_flanger_state *s, float x,
    legacy_first_order_coeff hp, float step, float width, unsigned delay,
    float feedback, float dry, float wet, int sine, const float *table, int enabled);

int legacy_flanger_controls_set(legacy_flanger_controls *p,unsigned pos,fx_u8 v);

int legacy_flanger_port_set(legacy_flanger_port *p,unsigned pos,fx_u8 v);

float legacy_flanger_port_tick(legacy_flanger_port *p,float x,const float *sine);

float legacy_flanger_step(fx_u8 v);

float legacy_flanger_width(fx_u8 v);

float legacy_flanger_feedback(fx_u8 v);
#endif
