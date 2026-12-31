#ifndef CP100FX_POLY_PITCH_RESEARCH_H
#define CP100FX_POLY_PITCH_RESEARCH_H
#include "../fx.h"
#define POLY_MAX_N 1024u
#define POLY_BINS (POLY_MAX_N/2u+1u)
/* Fixed mode per instance: 256/512/1024 FFT, 4x overlap, fixed N latency.
 * Reinitialize mode outside processing. Host reference, not qualified SHARC. */
typedef struct {
    unsigned n,hop,pos,clock,ticks,primed;
    float target,ratio,wet,wet_current;
    float input[POLY_MAX_N],ola[2u*POLY_MAX_N];
    float window[POLY_MAX_N],wr[POLY_MAX_N/2u],wi[POLY_MAX_N/2u];
    float re[POLY_MAX_N],im[POLY_MAX_N];
    float prev[POLY_BINS],sphase[POLY_BINS],mag[POLY_BINS],dominant[POLY_BINS],freq[POLY_BINS],seed[POLY_BINS];
    unsigned live[POLY_BINS];
} poly_pitch;
int poly_pitch_init(poly_pitch *s,unsigned mode);
void poly_pitch_reset(poly_pitch *s);
int poly_pitch_set(poly_pitch *s,float cents,float wet);
int poly_pitch_process(poly_pitch *s,float *left,unsigned frames);
unsigned poly_pitch_latency(const poly_pitch *s);
#endif
