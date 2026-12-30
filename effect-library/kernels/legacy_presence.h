#ifndef LEGACY_PRESENCE_H
#define LEGACY_PRESENCE_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_dsp_utils.h"

typedef struct {legacy_biquad shelf;float gain_db;} legacy_presence_controls;

typedef struct {legacy_df2_state shelf;} legacy_presence_state;

/* ID9 pos7. Presence is a separate shelf, not the high Master band. */
int legacy_presence_set(legacy_presence_controls *c,uint8_t v);

float legacy_presence_process(legacy_presence_state *s,const legacy_presence_controls *c,int selected,float x);
#endif
