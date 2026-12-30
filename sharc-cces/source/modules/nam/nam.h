#ifndef CP100FX_DSP_NAM_H
#define CP100FX_DSP_NAM_H
#include "../../dsp/dsp_chain.h"

enum {
    CP100FX_NAM_OFF = 0, CP100FX_NAM_WARMING = 1,
    CP100FX_NAM_FADING_IN = 2, CP100FX_NAM_ACTIVE = 3,
    CP100FX_NAM_FADING_OUT = 4, CP100FX_NAM_FAULT = 5
};
#define CP100FX_NAM_WARM_BLOCKS 224u
#define CP100FX_NAM_FADE_BLOCKS 4u

typedef struct {
    float *nam_out, *nam_zero; /* owner supplies aligned internal buffers */
    volatile int status;
    volatile unsigned int crc, enable_request, bypass, state, warm_remaining;
    volatile unsigned int blocks, mode1_before, mode1_after;
    unsigned int mix_steps;
} cp100fx_nam_context_t;

extern const cp100fx_dsp_ops_t cp100fx_nam;
/* Foreground, after inference stops; the fixed ASM engine is not reentrant. */
int nam_acquire_model(cp100fx_nam_context_t *ctx);
void nam_publish_model(cp100fx_nam_context_t *ctx, int valid, unsigned int crc);
#endif
