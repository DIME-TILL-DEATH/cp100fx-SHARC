#ifndef CP100FX_ADT_RESEARCH_H
#define CP100FX_ADT_RESEARCH_H
#include "../fx.h"
#define ADT_RING 2048u
typedef struct {
    float ring[ADT_RING];
    unsigned write, countdown, filled;
    uint32_t rng, seed;
    float tightness, wet, wet_current, delay, target;
    fx_switch sw;
} pitch_adt;
void pitch_adt_init(pitch_adt *s,uint32_t seed);
void pitch_adt_reset(pitch_adt *s);
int pitch_adt_set(pitch_adt *s,float tightness,float wet);
int pitch_adt_enable(pitch_adt *s,unsigned enable);
/* L is mono input/dry output, R is output only (distinct buffers). */
int pitch_adt_process(pitch_adt *s,float *left,float *right,unsigned frames);
#endif
