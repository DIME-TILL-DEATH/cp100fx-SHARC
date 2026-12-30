#ifndef CP100FX_MODULE_FLANGER_H
#define CP100FX_MODULE_FLANGER_H

#include "../fx_slot.h"
#include "../../../../effect-library/fx_flanger.h"

/* Caller-owned stereo context; no global history or compile-time flag. */
typedef struct {
    fx_flanger instance;
    volatile fx_flanger_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_flanger_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_flanger_stereo;

typedef struct {
    fx_flanger_mono instance;
    volatile fx_flanger_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_flanger_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_flanger_mono;

#endif
