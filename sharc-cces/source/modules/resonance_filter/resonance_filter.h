#ifndef CP100FX_MODULE_RESONANCE_FILTER_H
#define CP100FX_MODULE_RESONANCE_FILTER_H

#include "../fx_slot.h"
#include "../../../../effect-library/fx_resonance_filter.h"

/* Caller-owned stereo context; no global history or compile-time flag. */
typedef struct {
    fx_resonance_filter instance;
    volatile fx_resonance_filter_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_resonance_filter_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_resonance_filter_stereo;

typedef struct {
    fx_resonance_filter_mono instance;
    volatile fx_resonance_filter_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_resonance_filter_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_resonance_filter_mono;

#endif
