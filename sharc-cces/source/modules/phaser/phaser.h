#ifndef CP100FX_MODULE_PHASER_H
#define CP100FX_MODULE_PHASER_H

#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_phaser.h"

/* Native DSP context: algorithm state and foreground/ISR publication. */
typedef legacy_phaser_controls cp100fx_phaser_controls_t;
typedef struct {fx_switch sw;legacy_phaser_port channel[2];
    volatile cp100fx_phaser_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_phaser_instance_t;
typedef struct {fx_switch sw; legacy_phaser_port channel;
    volatile cp100fx_phaser_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_phaser_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_phaser_stereo;
extern const cp100fx_dsp_ops_t cp100fx_phaser_mono;

#endif
