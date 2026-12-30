#ifndef LEGACY_TREMOLO_H
#define LEGACY_TREMOLO_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include "fx_types.h"
#include <math.h>


/* Research reference, MONO SW12D5F7 and ordinary caller12654E/12673B.
 * No LED/PWM, CCES integration or original libm equivalence. */
typedef struct {float a,b;} legacy_tremolo_pair;

/* Partial control-law reconstruction, not original source or a complete effect.
 * MONO LDR blob 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * Evidence: docs/legacy_firmware/tremolo-reconstruction.md.
 * Valid UI values: 0..127; TAP time: nonzero milliseconds.
 * libm substitutes for legacy math helpers; not bit-exact SHARC arithmetic.
 * This header is deliberately not included by the production build.
 */
typedef struct {
    float shaping;       /* DM 0xE4BE1 */
    float normalized;    /* DM 0xE4BF1 */
    float threshold;     /* DM 0xE4BF2 immediately after setter */
} legacy_tremolo_modulation;

typedef struct {
    float phase,phase_b,step,depth;
    legacy_tremolo_modulation mod;
    legacy_tremolo_pair wave,target,gain;
    fx_u16 time_ms;
    unsigned type;
    int stereo,enabled;
} legacy_tremolo_state;

void legacy_tremolo_init(legacy_tremolo_state *s);

/* ID10 positions. Valid wire values, zero TAP rejected by reference policy. */
int legacy_tremolo_set(legacy_tremolo_state *s,unsigned pos,fx_u8 v);

float legacy_tremolo_sine(float p,float shape,const float *bipolar);

float legacy_tremolo_smooth(float g,float target);

/* Called subroutine semantics: advances phase even if disabled. Caller below
 * skips it during ordinary bypass. Table 69002A has 65536 bipolar entries. */
void legacy_tremolo_tick(legacy_tremolo_state *s,const float *bipolar);

/* Ordinary ISR: skip disabled LFO, force gains to one, then multiply late
 * after time returns. Other routing, limiter/monitor and LEDs are external. */
legacy_tremolo_pair legacy_tremolo_process(legacy_tremolo_state *s,legacy_tremolo_pair in,const float *bipolar);

float legacy_tremolo_intensity(fx_u8 value);

float legacy_tremolo_rate_step(fx_u8 value);

float legacy_tremolo_time_step(fx_u16 milliseconds);

legacy_tremolo_modulation legacy_tremolo_lfo_mod(fx_u8 value);
/* Single phase, one gain and one waveform computation per sample. */
float legacy_tremolo_tick_mono(float *phase,float *gain,float step,float depth,
    legacy_tremolo_modulation mod,unsigned type,float in,const float *bipolar);
#endif
