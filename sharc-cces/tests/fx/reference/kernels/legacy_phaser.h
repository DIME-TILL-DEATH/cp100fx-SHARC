#ifndef LEGACY_PHASER_H
#define LEGACY_PHASER_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include "fx_types.h"
#include <math.h>
#include "legacy_dsp_utils.h"

typedef struct {
    float stage[12], phase, feedback_sample, ramp;
    legacy_first_order_state hpf;
} legacy_phaser_state;

typedef struct {
    legacy_first_order_coeff hp;
    float step,width,center,feedback,dry,wet;
    unsigned stages;
    int enabled;
} legacy_phaser_controls;

typedef struct {
    legacy_phaser_state dsp;
    legacy_phaser_controls c;
} legacy_phaser_port;

/* SW12A266: raw wire 0..4 -> 3..7 loop iterations, plus one fixed section.
 * UI text uses 4+2*v instead; preserve wire behavior.
 */
unsigned legacy_phaser_stages(fx_u8 v);

float legacy_phaser_coefficient(float phase, float width, float center);

float legacy_phaser_tick(legacy_phaser_state *s, float x,
    legacy_first_order_coeff hp, float step, float width, float center,
    unsigned stages, float feedback, float dry, float wet, int enabled);

int legacy_phaser_controls_set(legacy_phaser_controls *p,unsigned pos,fx_u8 v);

int legacy_phaser_port_set(legacy_phaser_port *p,unsigned pos,fx_u8 v);

float legacy_phaser_port_tick(legacy_phaser_port *p,float x);

float legacy_phaser_step(fx_u8 v);

float legacy_phaser_center(fx_u8 v);

float legacy_phaser_width(fx_u8 v);

float legacy_phaser_feedback(fx_u8 v);
#endif
