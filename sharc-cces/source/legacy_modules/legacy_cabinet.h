#ifndef LEGACY_CABINET_H
#define LEGACY_CABINET_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_fir_common.h"

typedef struct {float volume;int enabled,wet;} legacy_cab_controls;

int legacy_cab_set(legacy_cab_controls *c,unsigned pos,uint8_t v);

float legacy_cab_route(legacy_fir_latches *s,const legacy_cab_controls *c,float x,float cab_return);

/* Decode a left-aligned signed PCM24 word, ignoring its low 8 bits.
 * Original 1.19e-7, intentionally not exactly 2^-23. */
float legacy_ir_pcm24(uint32_t wire);

/* Separate conventional chronological FIR oracle for future IR8192 player.
 * Not a claim of original accelerator alignment/latency/gain.
 * history zeroed by caller, taps[0] multiplies current sample, n>0. */
float legacy_ir_direct_tick(float *history,unsigned *cursor,const float *taps,unsigned n,float x);
#endif
