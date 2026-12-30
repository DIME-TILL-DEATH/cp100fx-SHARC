#ifndef CP100FX_MODULE_POWER_AMP_H
#define CP100FX_MODULE_POWER_AMP_H
#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_power_amp.h"
#include "legacy_amp_banks.h"
/* CLASSIC only; owner excluded this algorithm from performance tuning. */
typedef legacy_amp_controls cp100fx_power_amp_controls_t;
typedef struct {
    fx_switch sw;
    float taps[1024],history[2][1024];unsigned cursor[2];
    cp100fx_power_amp_controls_t c;
    volatile cp100fx_power_amp_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_power_amp_instance_t;
typedef struct {
    fx_switch sw;
    float taps[1024],history[1024];unsigned cursor;
    cp100fx_power_amp_controls_t c;
    volatile cp100fx_power_amp_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_power_amp_mono_instance_t;
extern const cp100fx_dsp_ops_t cp100fx_power_amp_stereo;
extern const cp100fx_dsp_ops_t cp100fx_power_amp_mono;
#endif
