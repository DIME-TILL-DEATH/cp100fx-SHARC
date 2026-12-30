#ifndef LEGACY_EARLY_REFLECTIONS_H
#define LEGACY_EARLY_REFLECTIONS_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include "fx_types.h"
#include <math.h>
#include "legacy_time_common.h"

typedef struct { float ring[16384], ramp; unsigned cursor; fx_u16 taps[30]; } legacy_er_state;

typedef struct { float a,b; } legacy_er_pair;


extern const fx_u16 legacy_er_base_taps[30];

extern const fx_u8 legacy_er_weights[2][15];

void legacy_er_set_scale(legacy_er_state *s,float scale);

void legacy_er_set_size(legacy_er_state *s,fx_u8 v);

float legacy_er_read(const legacy_er_state *s,unsigned offset);

void legacy_er_write(legacy_er_state *s,unsigned offset,float x);

/* SW12764F..1278DF, mathematical order; parallel SHARC summation differs. */
legacy_er_pair legacy_er_core(legacy_er_state *s,float x);

/* SW12790D wrapper consumes one mono input, publishes two wet outputs. */
legacy_er_pair legacy_er_tick(legacy_er_state *s,float x,float wet,int enabled);

float legacy_early_wet(fx_u8 v);

#endif
