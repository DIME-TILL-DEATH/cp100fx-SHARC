#ifndef LEGACY_REVERB_DEFAULT_H
#define LEGACY_REVERB_DEFAULT_H
#include "legacy_reverb_core.h"

/* MONO type0, SW12AD26..12AF03 plus alternate branches12B08A..12B17E.
 * Explicit valid line lengths/gains; original control initialization and
 * outer predelay/wet/tail wrapper are not part of this reference. */
#define LEGACY_RVD_COMB_WORDS 28778u
#define LEGACY_RVD_AP_WORDS 9910u
#define LEGACY_RVD_WORDS (16u*LEGACY_RVD_COMB_WORDS+8u*LEGACY_RVD_AP_WORDS)
typedef struct {
    float ring[LEGACY_RVD_WORDS], short_ring[256], history[16], phase;
    unsigned comb_pos[16], ap_pos[8], cursor;
} legacy_rvd_state;
typedef struct {
    unsigned comb_len[16], ap_len[8];
    float gain[16], damping, phase_step;
    int alternate;
} legacy_rvd_controls;
/* No mutation on invalid lengths. Other inputs must be finite, phase in
 * [0,1], phase_step nonnegative, cursor<256 and active positions in range. */
static inline int legacy_rvd_valid(const legacy_rvd_controls *c)
{
    for(unsigned i=0;i<16;i++)if(!c->comb_len[i]||c->comb_len[i]>LEGACY_RVD_COMB_WORDS)return 0;
    for(unsigned i=0;i<8;i++)if(!c->ap_len[i]||c->ap_len[i]>LEGACY_RVD_AP_WORDS)return 0;
    return 1;
}
static inline float legacy_rvd_interpolate(const legacy_rvd_state *s,float off)
{
    unsigned n=(unsigned)off;float f=off-n;
    unsigned i=(s->cursor+n)&255u;
    return s->short_ring[i]*(1-f)+s->short_ring[(i+1)&255u]*f;
}
static inline float legacy_rvd_bank(legacy_rvd_state *s,const legacy_rvd_controls *c,unsigned ch,float x)
{
    float a=0;
    for(unsigned j=0;j<8;j++){
        unsigned i=8*ch+j,k=i*LEGACY_RVD_COMB_WORDS+s->comb_pos[i];
        float y=s->ring[k];a+=y;
        float gain=c->alternate?-1.0f:c->gain[i];
        s->history[i]=(1-c->damping)*(gain*y)+c->damping*s->history[i];
        s->ring[k]=s->history[i]+x;
        if(++s->comb_pos[i]>=c->comb_len[i])s->comb_pos[i]=0;
    }
    for(unsigned j=0;j<4;j++){
        unsigned i=4*ch+j,k=16u*LEGACY_RVD_COMB_WORDS+i*LEGACY_RVD_AP_WORDS+s->ap_pos[i];
        float y=s->ring[k],u=a+0.7f*y;s->ring[k]=u;a=y-0.7f*u;
        if(++s->ap_pos[i]>=c->ap_len[i])s->ap_pos[i]=0;
    }
    return a;
}
static inline legacy_rv_pair legacy_rvd_tick(legacy_rvd_state *s,const legacy_rvd_controls *c,float x)
{
    s->phase+=c->phase_step;if(s->phase>1)s->phase=0;
    float p=s->phase>=.5f?1-s->phase:s->phase;
    s->short_ring[s->cursor]=x;
    float in_a=legacy_rvd_interpolate(s,p*255),in_b=legacy_rvd_interpolate(s,(.5f-p)*255);
    legacy_rv_pair y={legacy_rvd_bank(s,c,0,in_a),legacy_rvd_bank(s,c,1,in_b)};
    s->cursor=(s->cursor-1u)&255u;
    return y;
}
#endif
