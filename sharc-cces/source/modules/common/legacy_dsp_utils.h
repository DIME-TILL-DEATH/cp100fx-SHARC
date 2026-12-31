#ifndef LEGACY_DSP_UTILS_H
#define LEGACY_DSP_UTILS_H

/* Reconstructed MONO DSP primitives; see docs/legacy_firmware.
 * Explicit caller-owned state. */
#include "fx_types.h"
#include <math.h>


/* Source-assisted mathematical reference, not a bit-exact port.
 * MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * Evidence: docs/legacy_firmware/biquad-dynamics-reconstruction.md.
 * No board dependencies. Valid GUI tone bytes: 0..127.
 */
typedef struct { float b0,b1,b2,a1,a2; } legacy_biquad;

typedef struct { float x1,x2,y1,y2; } legacy_biquad_state;

/* Original shared cascade SW12540D..125423. Stored states are w[n-2],
 * w[n-1]; coefficient words are b2,b1,b0,signed a2,signed a1.
 * Keep arithmetic grouping; compile reference without reassociation/FMA. */
typedef struct {float w2,w1;} legacy_df2_state;

/* Source-assisted MONO reconstruction, not bit-exact target code.
 * See docs/legacy_firmware/ultima-cross-reference.md for LDR anchors.
 * 96000 is the original literal, NOT a tunable sample-rate argument.
 */
typedef struct { float b0, b1, a1; } legacy_first_order_coeff;

typedef struct { float x1, y1; } legacy_first_order_state;

/* MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * Algebraic subset only; see docs/legacy_firmware/remaining-controls.md.
 * Valid unsigned UI values 0..127; EQ offsets are signed bytes.
 * No audio processing, state transitions or original libm equivalence.
 */
typedef struct { float dry, wet; } legacy_crossfade_t;

legacy_biquad legacy_biquad_normalize(float b0,float b1,float b2,
                                                     float a0,float a1,float a2);

legacy_biquad legacy_peaking(float g,float hz,float q);

/* Shelf equations are source-assisted; original helper rounding is open. */
legacy_biquad legacy_shelf(float g,float hz,float slope,int high);

/* 12906A writes this order, not the CMSIS order. */
void legacy_peaking_pack_sharc(legacy_biquad c,float out[5]);

/* Equivalent direct-form mathematical reference, not original state layout. */
float legacy_biquad_sample(legacy_biquad c,legacy_biquad_state *s,float x);

float legacy_df2_tick(legacy_df2_state *s,legacy_biquad c,float x);

float legacy_df2_cascade(legacy_df2_state *s,const legacy_biquad *c,unsigned n,float x);

legacy_first_order_coeff legacy_first_order(float cutoff, int highpass);

float legacy_first_order_tick(legacy_first_order_state *s,
    legacy_first_order_coeff c, float x);

/* Isolated MONO reference. See modulation-er-reconstruction.md.
 * FL/PH source-assisted core; ER core checked against a limited VISA interpreter.
 * No board dependencies, original trig table generation or bit-exact claim.
 */
float legacy_mod_phase(float phase, float step);

float legacy_mod_triangle(float phase);

float legacy_mod_ramp(float g, int enabled, float up, float down);

float legacy_ctrl_n(fx_u8 v);

float legacy_ctrl_square(float x);

float legacy_ctrl_volume(fx_u8 v);

legacy_crossfade_t legacy_mod_mix(fx_u8 v);

float legacy_mod_hpf_argument(fx_u8 v);
/* Startup normalized/bipolar LFO tables: one nominal 65536-word period,
 * original 38C910A4 step, normalized phase offsets 0,21845,43690.
 * libm substitute, not original sine library bit parity.
 * Call outside audio; NULL skips unneeded tables. */
#define LEGACY_LFO_WORDS 65536u
void legacy_make_lfo_tables(float *sine0,float *sine1,float *sine2,float *bipolar);
/* Immutable compact LUT; index wraps at 65536. */
float legacy_lfo_bipolar(unsigned index);
/* Shared immutable table, no extra allocation. Explicitly preserve the
 * reference interpolation order when specializing a complete hot path. */
extern const float cp100fx_lfo_table[1025];
static inline float cp100fx_lfo_bipolar_hot(unsigned index)
{
    unsigned i=index&65535u,k=i>>6;
    float f=(float)(i&63u)*(1.f/64.f);
    return cp100fx_lfo_table[k]+(cp100fx_lfo_table[k+1u]-cp100fx_lfo_table[k])*f;
}
static inline float cp100fx_lfo_normalized_hot(unsigned index)
{return .5f*(1.f+cp100fx_lfo_bipolar_hot(index));}
float legacy_lfo_normalized(unsigned index);
/* Experimental three-phase lookup, one call, same immutable table. */
void cp100fx_lfo_normalized3(unsigned index,float out[3]);
#endif
