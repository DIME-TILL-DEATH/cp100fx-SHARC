#ifndef LEGACY_POWER_AMP_H
#define LEGACY_POWER_AMP_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_fir_common.h"

typedef struct {float master,level,compensation;int enabled,flat;} legacy_amp_controls;

/* 1261D8..126203 / 126724..12673A; isolated static transfer only. */
float legacy_amp_clip(float x);

int legacy_amp_set(legacy_amp_controls *c,unsigned pos,uint8_t v);

float legacy_amp_route(legacy_fir_latches *s,const legacy_amp_controls *c,float x,float amp_return);

/* Original ID23 type selection. Caller supplies 22 chronological 1024-word
 * banks from the pinned LDR; coefficient data not republished here.
 * Flat sets flag without rewriting the active bank. Exact FIR latency and
 * the complete Power Amp route remain outside this loader. */
int legacy_amp_select_bank(float active[1024],const float *banks,unsigned type,int *flat);

float legacy_amp_master(uint8_t v);

float legacy_amp_level(uint8_t v);

float legacy_amp_master_compensation(uint8_t v);
#endif
