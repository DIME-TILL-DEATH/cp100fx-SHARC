#ifndef FX_REVERB_CLASSIC_KERNEL_H
#define FX_REVERB_CLASSIC_KERNEL_H
#include "reverb_common.h"
#include <math.h>
#define LEGACY_RVD_COMB_WORDS 28778u
#define LEGACY_RVD_AP_WORDS 9910u
#define LEGACY_RVD_WORDS 225280u
typedef struct {
    float ring[LEGACY_RVD_WORDS], short_ring[256], history[16], phase;
    unsigned comb_pos[16], ap_pos[8], cursor;
} legacy_rvd_state;

typedef struct {
    unsigned comb_len[16], ap_len[8],comb_base[16],ap_base[8],used_words;
    float gain[16], damping, phase_step;
    int alternate;
} legacy_rvd_controls;

int legacy_rvd_valid(const legacy_rvd_controls *c);

float legacy_rvd_interpolate(const legacy_rvd_state *s,float off);

float legacy_rvd_bank(legacy_rvd_state *s,const legacy_rvd_controls *c,unsigned ch,float x);

legacy_rv_pair legacy_rvd_tick(legacy_rvd_state *s,const legacy_rvd_controls *c,float x);

void legacy_rvd_lengths(legacy_rvd_controls *c,float scale);

float legacy_rvd_decay_seconds(unsigned v);

void legacy_rvd_gains(legacy_rvd_controls *c,unsigned v);

float legacy_rvd_damping(unsigned v);

#endif
