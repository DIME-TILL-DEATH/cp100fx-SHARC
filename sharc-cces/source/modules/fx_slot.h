#ifndef CP100FX_FX_SLOT_H
#define CP100FX_FX_SLOT_H

#include <stddef.h>
#include "../dsp/dsp_chain.h"

/* Effect types are NOT chain positions and NOT yet wire IDs. A type
 * may have distinct mono/stereo operations and storage requirements. */
enum {
    CP100FX_FX_TYPE_NONE = 0u,
    CP100FX_FX_TYPE_EQ,
    CP100FX_FX_TYPE_MASTER_EQ,
    CP100FX_FX_TYPE_CHORUS,
    CP100FX_FX_TYPE_FLANGER,
    CP100FX_FX_TYPE_PHASER,
    CP100FX_FX_TYPE_TREMOLO,
    CP100FX_FX_TYPE_RESONANCE_FILTER,
    CP100FX_FX_TYPE_COMPRESSOR,
    CP100FX_FX_TYPE_PREAMP,   /* CLASSIC only */
    CP100FX_FX_TYPE_POWER_AMP, /* CLASSIC only */
    CP100FX_FX_TYPE_EARLY_REFLECTIONS /* separate spatial resource owner */
};

/* Slots use cp100fx_dsp_assign / cp100fx_dsp_assignment_status.
 * The chain owns allocation; no caller-supplied state binding. */
#endif
