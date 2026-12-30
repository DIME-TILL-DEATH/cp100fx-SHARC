#ifndef CP100FX_MODULE_RESONANCE_FILTER_H
#define CP100FX_MODULE_RESONANCE_FILTER_H

#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_resonance_filter.h"

/* Native DSP context: algorithm state and foreground/ISR publication. */
typedef struct {legacy_rf_controls c; unsigned rate;} cp100fx_resonance_filter_controls_t;
typedef struct {fx_switch sw;legacy_rf_state state[2];legacy_rf_controls c;unsigned rate;
    volatile cp100fx_resonance_filter_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_resonance_filter_instance_t;
typedef struct {fx_switch sw; legacy_rf_state state; legacy_rf_controls c; unsigned rate; 
    volatile cp100fx_resonance_filter_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_resonance_filter_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_resonance_filter_stereo;
extern const cp100fx_dsp_ops_t cp100fx_resonance_filter_mono;

#endif
