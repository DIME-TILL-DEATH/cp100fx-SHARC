#ifndef CP100FX_MODULE_FLANGER_H
#define CP100FX_MODULE_FLANGER_H

#include "../../config.h"
#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_flanger.h"

/* Native DSP context: algorithm state and foreground/ISR publication. */
typedef legacy_flanger_controls cp100fx_flanger_controls_t;
typedef struct {fx_switch sw;legacy_flanger_port channel[2];
    volatile cp100fx_flanger_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_flanger_instance_t;
typedef struct {fx_switch sw; legacy_flanger_port channel;
    volatile cp100fx_flanger_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_flanger_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_flanger_stereo;
extern const cp100fx_dsp_ops_t cp100fx_flanger_mono;
#if CP100FX_MOD_SHARED_PROBE
extern const cp100fx_dsp_ops_t cp100fx_flanger_shared_stereo;
#endif

#endif
