#ifndef CP100FX_CLASSIC_PITCH_RESEARCH_H
#define CP100FX_CLASSIC_PITCH_RESEARCH_H
#include "../fx.h"
#define CLASSIC_RING 256u
#define CLASSIC_SPAN 192.f
typedef struct {
    float ring[CLASSIC_RING];
    unsigned write;
    float phase, ratio, target, wet;
    fx_switch sw;
} classic_pitch;
void classic_pitch_init(classic_pitch *s);
void classic_pitch_reset(classic_pitch *s);
int classic_pitch_set(classic_pitch *s, float cents, float wet);
int classic_pitch_expression(classic_pitch *s, float heel, float toe, float position);
int classic_pitch_enable(classic_pitch *s, unsigned enable);
int classic_pitch_process(classic_pitch *s, float *left, unsigned frames);
#endif
