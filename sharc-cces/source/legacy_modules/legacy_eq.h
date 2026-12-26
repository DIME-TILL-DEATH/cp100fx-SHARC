#ifndef LEGACY_EQ_H
#define LEGACY_EQ_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_dsp_utils.h"

typedef struct {
    legacy_biquad band[5];
    float gain_db[5],hz[5],q[5];
    legacy_first_order_coeff hp,lp;
    int pre,enabled;
} legacy_eq_controls;

typedef struct {legacy_df2_state band[5];legacy_first_order_state hp,lp;} legacy_eq_state;

/* Safe reference initialization, not original cold-start default preset. */
void legacy_eq_init(legacy_eq_controls *c);

void legacy_eq_recalc(legacy_eq_controls *c,unsigned i);

/* ID9 parametric gain/cuts/placement only. Presence and Master are separate
 * stages; deliberately reject their positions here. */
int legacy_eq_set(legacy_eq_controls *c,unsigned pos,uint8_t v);

/* ID22 frequency and Q signed byte. Reject nonphysical arguments; this is
 * an explicit reference API policy, not evidence of original validation. */
int legacy_eq_set_band(legacy_eq_controls *c,unsigned pos,uint8_t wire);

/* MONO ordinary route: pre selector moves ONLY the five bands. The two
 * first-order cuts remain after cabinet/master. Post band and both cut
 * histories advance even if the EQ output is bypassed. */
float legacy_eq_pre(legacy_eq_state *s,const legacy_eq_controls *c,float x);

float legacy_eq_post(legacy_eq_state *s,const legacy_eq_controls *c,float x);

float legacy_eq_lpf_argument(uint8_t v);

/* band must be 0..4, and offset within the original GUI range. */
int legacy_eq_frequency(unsigned band, int8_t offset);

float legacy_eq_q(int8_t offset);
#endif
