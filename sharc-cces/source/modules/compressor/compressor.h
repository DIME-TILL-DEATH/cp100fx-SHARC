#ifndef CP100FX_MODULE_COMPRESSOR_H
#define CP100FX_MODULE_COMPRESSOR_H
#include "../fx_slot.h"
#include "../common/fx.h"
#include "legacy_compressor.h"
/* Mono uses a single detector, stereo links the two peaks. */
typedef legacy_compressor_controls cp100fx_compressor_controls_t;
typedef struct {
    fx_switch sw;
    legacy_compressor_state state;
    cp100fx_compressor_controls_t c;
    volatile cp100fx_compressor_controls_t snapshots[2];
    volatile unsigned int generation, enabled, initialized, fault;
    unsigned int applied;
} cp100fx_compressor_instance_t;
typedef cp100fx_compressor_instance_t cp100fx_compressor_mono_instance_t;
extern const cp100fx_dsp_ops_t cp100fx_compressor_stereo;
extern const cp100fx_dsp_ops_t cp100fx_compressor_mono;
#endif
