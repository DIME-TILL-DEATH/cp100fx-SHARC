#ifndef LEGACY_RESONANCE_FILTER_H
#define LEGACY_RESONANCE_FILTER_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>


/* MONO SW129B22, isolated research reference. All filter/modulation paths;
 * legacy rand() provider reconstructed separately; injection remains supported. */
typedef uint32_t (*legacy_rf_random_fn)(uint32_t seed,void *context);

typedef struct {
    float step,lo,hi,resonance,threshold,attack,release,volume,external,dry,wet;
    unsigned mode,filter,lfo;
    uint16_t time_ms;
    int enabled;
} legacy_rf_controls;

typedef struct {
    float envelope,phase,random_phase,held,target;
    uint32_t seed;
    float previous_input,stage[4];
} legacy_rf_state;

float legacy_rf_step(uint8_t v);

float legacy_rf_lpf_control(uint8_t v);

float legacy_rf_hpf_control(uint8_t v);

float legacy_rf_resonance_control(uint8_t v);

float legacy_rf_threshold_control(uint8_t v);

float legacy_rf_volume_control(uint8_t v);

float legacy_rf_ext_control(uint8_t v);

/* Original srand: low word = seed-1 modulo 32 bits, high word = 0.
 * RF reseeds at every refresh. Keep unsigned wrap defined by C. */
uint64_t legacy_rand_seed(uint32_t seed);

uint32_t legacy_rand_step(uint64_t *state);

uint32_t legacy_rf_original_random(uint32_t seed,void *context);

/* Valid wire parameters; init/preset order supplied by caller. */
int legacy_rf_set(legacy_rf_controls *c,unsigned pos,uint8_t v);

/* 129C1B..129DD0, signed input envelope, half-scale triangle and
 * random sample/hold. Return failure without mutation if a new random
 * value is needed but no original/random provider was supplied. */
int legacy_rf_modulate(legacy_rf_state *s,const legacy_rf_controls *c,float x,
    legacy_rf_random_fn next,void *context,float *mod);

/* 129B50..129C16: coefficients change each sample; no static biquad.
 * Preserve rounding of 1-(1-f) and original negative dry contribution. */
float legacy_rf_core(legacy_rf_state *s,const legacy_rf_controls *c,float x,float mod);

/* Original caller bypasses the routine if RF disabled; no state update. */
int legacy_rf_process(legacy_rf_state *s,const legacy_rf_controls *c,float x,
    legacy_rf_random_fn next,void *context,float *out);

/* Use the recovered RF reseed/step provider, not the host libc RNG. */
int legacy_rf_process_original(legacy_rf_state *s,const legacy_rf_controls *c,float x,float *out);
#endif
