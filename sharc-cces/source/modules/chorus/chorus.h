#ifndef CP100FX_MODULE_CHORUS_H
#define CP100FX_MODULE_CHORUS_H

#include "../fx_slot.h"
#include "../../../../effect-library/fx_chorus.h"

/* Caller-owned stereo context; no global history or compile-time flag. */
typedef struct {
    fx_chorus instance;
    volatile fx_chorus_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_chorus_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_chorus_stereo;

typedef struct {
    fx_chorus_mono instance;
    volatile fx_chorus_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_chorus_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_chorus_mono;

#endif
