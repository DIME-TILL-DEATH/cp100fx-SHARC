#ifndef CP100FX_MODULE_TREMOLO_H
#define CP100FX_MODULE_TREMOLO_H

#include "../fx_slot.h"
#include "../../../../effect-library/fx_tremolo.h"

/* Caller-owned stereo context; no global history or compile-time flag. */
typedef struct {
    fx_tremolo instance;
    volatile fx_tremolo_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_tremolo_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_tremolo_stereo;

typedef struct {
    fx_tremolo_mono instance;
    volatile fx_tremolo_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_tremolo_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_tremolo_mono;

#endif
