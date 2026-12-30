#ifndef CP100FX_MODULE_EQ_H
#define CP100FX_MODULE_EQ_H

#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_eq.h"

/* Native DSP context: algorithm state and foreground/ISR publication. */
typedef legacy_eq_controls cp100fx_eq_controls_t;
typedef struct {fx_switch sw;legacy_eq_state state[2];legacy_eq_controls c;
    volatile cp100fx_eq_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_eq_instance_t;
typedef struct {fx_switch sw; legacy_eq_state state; cp100fx_eq_controls_t c; 
    volatile cp100fx_eq_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_eq_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_eq_stereo;
extern const cp100fx_dsp_ops_t cp100fx_eq_mono;

#endif
