#ifndef CP100FX_MODULE_EQ_H
#define CP100FX_MODULE_EQ_H

#include "../fx_slot.h"
#include "../../../../effect-library/fx_eq.h"

/* Caller-owned stereo context; no global history or compile-time flag. */
typedef struct {
    fx_eq instance;
    volatile fx_eq_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_eq_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_eq_stereo;

typedef struct {
    fx_eq_mono instance;
    volatile fx_eq_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_eq_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_eq_mono;

#endif
