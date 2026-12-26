#ifndef LEGACY_FIR_COMMON_H
#define LEGACY_FIR_COMMON_H

/* Research-only reconstructed MONO module. See docs/legacy_firmware.
 * No production inclusion; explicit caller-owned state. */
#include <stdint.h>
#include <math.h>


/* Original ordinary MONO route B78D2=0, separated from accelerator
 * hardware, fades, alternate routing, Presence, output master and ISR.
 * Do not assume the two half-IR hardware outputs have exact 4096-tap
 * alignment. Explicit previous FIR returns are inputs to this model. */
enum {LEGACY_FIR_BLOCK=24,LEGACY_CAB_RING=4119,LEGACY_AMP_RING=1047};

typedef struct {float amp_input,cab_input;} legacy_fir_latches;

typedef struct {
    float primary[LEGACY_CAB_RING],auxiliary[LEGACY_CAB_RING],amp[LEGACY_AMP_RING];
    unsigned cab_cursor,amp_cursor;
} legacy_fir_exchange_state;

/* SW12602E..12608F. Input block has already been captured. A/C/B return
 * arrays were produced earlier by hardware, not computed in this call.
 * No aliasing between inputs, outputs and state. Valid cursors required. */
void legacy_fir_exchange24(legacy_fir_exchange_state *s,float ir_volume,
    const float cab_in[24],const float amp_in[24],
    const float primary_return[24],const float aux_return[24],const float amp_return[24],
    float cabinet_out[24],float amp_out[24]);
#endif
