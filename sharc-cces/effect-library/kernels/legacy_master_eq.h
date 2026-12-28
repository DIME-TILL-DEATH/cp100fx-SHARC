#ifndef LEGACY_MASTER_EQ_H
#define LEGACY_MASTER_EQ_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>
#include "legacy_dsp_utils.h"

/* Original parameter windows checked; coefficients use the source-assisted
 * RBJ helpers, not an instruction-exact port of the firmware math library.
 * Explicit stage calls avoid claiming unresolved alternate-route placement. */
typedef struct {legacy_biquad band[3];float gain_db[3],mid_hz;uint16_t frequency_wire;int pending,enabled;} legacy_master_controls;

typedef struct {legacy_df2_state band[3];} legacy_master_state;

void legacy_master_recalc(legacy_master_controls *c,unsigned i);

int legacy_master_init(legacy_master_controls *c,float mid_hz);

/* ID9 positions 8/9/10/11. Position10 consumes high then low byte.
 * Invalid completed frequency is consumed but leaves valid coefficients
 * intact (reference safety policy, not original parameter validation). */
int legacy_master_set(legacy_master_controls *c,unsigned pos,uint8_t v);

float legacy_master_process(legacy_master_state *s,const legacy_master_controls *c,float x);
#endif
