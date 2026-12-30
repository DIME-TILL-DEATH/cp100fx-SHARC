#ifndef LEGACY_CHORUS_H
#define LEGACY_CHORUS_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include "fx_types.h"
#include <math.h>
#include "legacy_dsp_utils.h"

/* Original MONO Chorus, all six types (wire 0..5, internal 1..6).
 * Caller owns invocation, valid controls, initialized sine tables and Detune window.
 * A/B are logical pointer slots of the old MONO routine. */
typedef struct {float a,b;} legacy_chorus_pair;

typedef struct {
    float ring[2048],phase,ramp,held_mod;
    unsigned cursor;
    legacy_first_order_state hp,mid_hp,mid_lp;
} legacy_chorus_state;

typedef struct {
    float step,width,dry,wet;
    unsigned delay,type,variant;
    fx_u8 rate_wire,width_wire,delay_wire;
    legacy_first_order_coeff hp;
    int enabled;
} legacy_chorus_controls;

float legacy_chorus_width(unsigned type,fx_u8 v);

unsigned legacy_chorus_delay(unsigned type,fx_u8 v);

float legacy_chorus_step(unsigned type,fx_u8 v);

void legacy_chorus_geometry(legacy_chorus_controls *c);

void legacy_chorus_rate(legacy_chorus_controls *c);

/* ID5. On original type 4 (wire3) the rate helper runs again;
 * types 1..3 only change type/variant, types 5/6 leave variant alone. Caller sends initial valid type
 * before other controls. */
int legacy_chorus_set(legacy_chorus_controls *c,unsigned pos,fx_u8 v);

float legacy_chorus_tap(const legacy_chorus_state *s,const legacy_chorus_controls *c,float lfo);

/* Startup125CAF..125CE1: sqrt triangle amplitude window, not a second
 * writable delay ring. Original sqrt/div helpers replaced by sqrtf/division. */
void legacy_chorus_make_window(float win[2048]);

/* The second half of the original window is its exact mirror. */
float legacy_chorus_detune_tap(const legacy_chorus_state *s,float p,const float win[1024]);

float legacy_chorus_half_shift(float p);

/* Three normalized sine tables in original startup, same index with
 * offsets 0,21845,43690 mod65536. Only types3/4 use the sine tables;
 * type5 needs the first 1024 words of the symmetric window, others may pass NULL.
 * Invalid type returns input without updating state. held_mod mirrors
 * C0061, retained on type changes, used by type6. */
legacy_chorus_pair legacy_chorus_tick(legacy_chorus_state *s,const legacy_chorus_controls *c,
    legacy_chorus_pair in,const float *sine0,const float *sine1,const float *sine2,const float *win);
/* L projection of the existing chorus algorithm: only the required
 * modulation taps, same ring and retained modulation state. */
float legacy_chorus_tick_mono(legacy_chorus_state *s,const legacy_chorus_controls *c,
    float in,const float *sine0,const float *sine1,const float *sine2,const float *win);
#endif
