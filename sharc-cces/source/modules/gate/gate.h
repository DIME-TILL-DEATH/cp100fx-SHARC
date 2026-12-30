#ifndef MODULE_GATE_H
#define MODULE_GATE_H
#include "../../dsp/dsp_chain.h"
#include "../../config.h"
typedef struct {
    volatile unsigned int enabled;
    volatile float threshold, attack, decay;
    float release, envelope, gain, mix;
    unsigned int opened, prepared;
    float gains[CP100FX_AUDIO_BLOCK_FRAMES];
} cp100fx_gate_context_t;
extern const cp100fx_dsp_ops_t cp100fx_gate;
#endif
