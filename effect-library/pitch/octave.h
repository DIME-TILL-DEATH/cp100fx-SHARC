#ifndef CP100FX_POLY_OCTAVE_RESEARCH_H
#define CP100FX_POLY_OCTAVE_RESEARCH_H
#include "../fx.h"
#define OCTAVE_BANDS 80u
typedef struct {
    float d0,d1r,d1i,d2r,d2i,c1r,c1i,c2r,c2i;
    float s1r,s1i,s2r,s2i,prev_i,sign;
} octave_band;
typedef struct {
    octave_band bands[OCTAVE_BANDS];
    float d1[32],d2[16],i1[32],i2[16],out[6];
    unsigned dp1,dp2,ip1,ip2,phase;
    float dry,down,up;
    fx_switch sw;
} poly_octave;
void poly_octave_init(poly_octave *s);
void poly_octave_reset(poly_octave *s);
int poly_octave_set(poly_octave *s,float dry,float down,float up);
int poly_octave_enable(poly_octave *s,unsigned enable);
int poly_octave_process(poly_octave *s,float *left,unsigned frames);
#endif
