#ifndef CP100FX_MODULE_PHASER_H
#define CP100FX_MODULE_PHASER_H

#include "../fx_slot.h"
#include "../../../../effect-library/fx_phaser.h"

/* Caller-owned stereo context; no global history or compile-time flag. */
typedef struct {
    fx_phaser instance;
    volatile fx_phaser_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_phaser_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_phaser_stereo;

typedef struct {
    fx_phaser_mono instance;
    volatile fx_phaser_controls snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_phaser_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_phaser_mono;

#endif
