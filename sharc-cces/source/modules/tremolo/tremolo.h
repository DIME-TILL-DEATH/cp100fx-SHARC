#ifndef CP100FX_MODULE_TREMOLO_H
#define CP100FX_MODULE_TREMOLO_H

#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_tremolo.h"
#include "../../config.h"
#include "tremolo_saw.h"
#include "tremolo_sine.h"
#include "tremolo_control.h"

/* Native DSP context: algorithm state and foreground/ISR publication. */
typedef struct {
    float step, depth;
    legacy_tremolo_modulation mod;
    fx_u16 time_ms;
    unsigned type, rate;
    int stereo;
#if CP100FX_TREMOLO_FAST_SAW
    cp100fx_tremolo_saw_t saw;
#endif
} cp100fx_tremolo_controls_t;
typedef struct {fx_switch sw;legacy_tremolo_state state;unsigned rate;
#if CP100FX_TREMOLO_FAST_SAW
    cp100fx_tremolo_saw_t saw;
#endif
    volatile cp100fx_tremolo_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
#if CP100FX_TREMOLO_SINE_PROBE
    unsigned int fast_sine;
#endif
} cp100fx_tremolo_instance_t;
typedef struct {fx_switch sw; float phase, gain; cp100fx_tremolo_controls_t c;
    volatile cp100fx_tremolo_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
#if CP100FX_TREMOLO_SINE_PROBE
    unsigned int fast_sine;
#endif
} cp100fx_tremolo_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_tremolo_stereo;
extern const cp100fx_dsp_ops_t cp100fx_tremolo_mono;
#if CP100FX_TREMOLO_SINE_PROBE
extern const cp100fx_dsp_ops_t cp100fx_tremolo_sine_probe_mono,cp100fx_tremolo_sine_probe_stereo;
#if CP100FX_TREMOLO_CONTROL_PROBE
extern const cp100fx_dsp_ops_t cp100fx_tremolo_control_mono,cp100fx_tremolo_control_stereo;
#endif
#endif

#endif
