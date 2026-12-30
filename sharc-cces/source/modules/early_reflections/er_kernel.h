#ifndef CP100FX_ER_KERNEL_H
#define CP100FX_ER_KERNEL_H

/* Reconstructed ER kernel; caller provides external ring storage. */
#include "../common/fx_types.h"
#include <math.h>
#include "legacy_time_common.h"

typedef struct { float *ring; float ramp; unsigned cursor; fx_u16 taps[30]; } cp100fx_er_state;

typedef struct { float a,b; } cp100fx_er_pair;


extern const fx_u16 cp100fx_er_base_taps[30];

extern const fx_u8 cp100fx_er_weights[2][15];

void cp100fx_er_set_scale(cp100fx_er_state *s,float scale);

void cp100fx_er_set_size(cp100fx_er_state *s,fx_u8 v);

float cp100fx_er_read(const cp100fx_er_state *s,unsigned offset);

void cp100fx_er_write(cp100fx_er_state *s,unsigned offset,float x);

/* SW12764F..1278DF, mathematical order; parallel SHARC summation differs. */
cp100fx_er_pair cp100fx_er_core(cp100fx_er_state *s,float x);

/* SW12790D wrapper consumes one mono input, publishes two wet outputs. */
cp100fx_er_pair cp100fx_er_tick(cp100fx_er_state *s,float x,float wet,int enabled);

float cp100fx_er_wet(fx_u8 v);

#endif
