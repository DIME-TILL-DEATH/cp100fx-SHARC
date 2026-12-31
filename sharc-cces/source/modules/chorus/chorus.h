#ifndef CP100FX_MODULE_CHORUS_H
#define CP100FX_MODULE_CHORUS_H

#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_chorus.h"
#include "../../config.h"

/* Native DSP context: algorithm state and foreground/ISR publication. */
typedef legacy_chorus_controls cp100fx_chorus_controls_t;
typedef struct {fx_switch sw;legacy_chorus_state state;legacy_chorus_controls c;
    volatile cp100fx_chorus_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
#if CP100FX_CHORUS_TRIPLE_PROBE
    unsigned int bench_triple;
#endif
} cp100fx_chorus_instance_t;
typedef cp100fx_chorus_instance_t cp100fx_chorus_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_chorus_stereo;
extern const cp100fx_dsp_ops_t cp100fx_chorus_mono;
#if CP100FX_CHORUS_TRIPLE_PROBE
extern const cp100fx_dsp_ops_t cp100fx_chorus_probe_mono,cp100fx_chorus_probe_stereo;
extern const cp100fx_dsp_ops_t cp100fx_chorus_block_mono,cp100fx_chorus_block_stereo;
#endif

#endif
