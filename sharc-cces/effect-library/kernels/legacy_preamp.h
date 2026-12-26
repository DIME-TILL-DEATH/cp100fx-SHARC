#ifndef LEGACY_PREAMP_H
#define LEGACY_PREAMP_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_dsp_utils.h"

typedef struct { float gain_db,hz,q; } legacy_tone_args;

/* MONO ID26. Shared six-section DF-II bank + asymmetric clip. Tone
 * coefficient generation remains algebraic/source-assisted. */
typedef struct {
    legacy_biquad band[6];
    float gain,volume;
    uint8_t low,mid,high;
    int enabled;
} legacy_preamp_controls;

typedef struct {legacy_df2_state band[6];float monitor;} legacy_preamp_state;

/* Six Preamp sections in coefficient memory order C00A6,AB,B0,B5,BA,BF.
 * Args only: actual processing order and other nonlinear stages not implied. */
void legacy_preamp_tone(uint8_t low,uint8_t mid,uint8_t high,legacy_tone_args a[6]);

void legacy_preamp_recalc(legacy_preamp_controls *c,unsigned pos);

int legacy_preamp_init(legacy_preamp_controls *c,uint8_t gain,uint8_t volume,
    uint8_t low,uint8_t mid,uint8_t high);

int legacy_preamp_set(legacy_preamp_controls *c,unsigned pos,uint8_t v);

float legacy_preamp_clip(float x);

float legacy_preamp_process(legacy_preamp_state *s,const legacy_preamp_controls *c,float x);

float legacy_preamp_gain(uint8_t v);
#endif
