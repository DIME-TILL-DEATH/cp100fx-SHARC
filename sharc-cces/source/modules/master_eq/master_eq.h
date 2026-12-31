#ifndef CP100FX_MODULE_MASTER_EQ_H
#define CP100FX_MODULE_MASTER_EQ_H

#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_master_eq.h"
#include "../common/eq_cascade.h"

/* Native DSP context: algorithm state and foreground/ISR publication. */
typedef legacy_master_controls cp100fx_master_eq_controls_t;
typedef struct {fx_switch sw;legacy_master_state state[2];legacy_master_controls c;
    volatile cp100fx_master_eq_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
#if CP100FX_EQ_ASM_PROBE
    cp100fx_eq_cascade_t cascade;
    unsigned asm_candidate;
#endif
} cp100fx_master_eq_instance_t;
typedef struct {fx_switch sw; legacy_master_state state; cp100fx_master_eq_controls_t c; 
    volatile cp100fx_master_eq_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
#if CP100FX_EQ_ASM_PROBE
    cp100fx_eq_cascade_t cascade;
    unsigned asm_candidate;
#endif
} cp100fx_master_eq_mono_instance_t;

extern const cp100fx_dsp_ops_t cp100fx_master_eq_stereo;
extern const cp100fx_dsp_ops_t cp100fx_master_eq_mono;

#if CP100FX_EQ_ASM_PROBE
extern const cp100fx_dsp_ops_t cp100fx_master_eq_asm_probe_stereo;
extern const cp100fx_dsp_ops_t cp100fx_master_eq_asm_direct_stereo;
extern const cp100fx_dsp_ops_t cp100fx_master_eq_asm_probe_mono;
#endif
#endif
