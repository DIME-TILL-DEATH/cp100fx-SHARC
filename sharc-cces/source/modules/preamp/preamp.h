#ifndef CP100FX_MODULE_PREAMP_H
#define CP100FX_MODULE_PREAMP_H
#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_preamp.h"
/* CLASSIC only; owner excluded this algorithm from performance tuning. */
typedef legacy_preamp_controls cp100fx_preamp_controls_t;
typedef struct {
    fx_switch sw;
    legacy_preamp_state state[2];
    cp100fx_preamp_controls_t c;
    volatile cp100fx_preamp_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_preamp_instance_t;
typedef struct {
    fx_switch sw;
    legacy_preamp_state state;
    cp100fx_preamp_controls_t c;
    volatile cp100fx_preamp_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_preamp_mono_instance_t;
extern const cp100fx_dsp_ops_t cp100fx_preamp_stereo;
extern const cp100fx_dsp_ops_t cp100fx_preamp_mono;
#endif
