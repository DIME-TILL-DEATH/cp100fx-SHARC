#include "gate.h"
#include "../../config.h"
#include "../../control/wire.h"
#include <math.h>

/* Mono raw-L detector, hysteresis, attack/decay laws and bypass ramp.
 * Apply gain after NAM, before IR; coefficient design in foreground. */
static int parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_gate_context_t *ctx = storage;
    const float fs = (float)CP100FX_AUDIO_SAMPLE_RATE_HZ;
    if (id == CP100FX_DSP_PARAM_ENABLE) {
        if (value > 1u) return 0;
        ctx->enabled = value;
        return 1;
    }
    if (value > GATE_MAX) return 0;
    switch (id) {
    case CP100FX_DSP_PARAM_THRESHOLD:
        ctx->threshold = expf(.1151292546497022f *
                         (float)-(int)(17.f + 70.f * (127.f - value) / 127.f));
        return 1;
    case CP100FX_DSP_PARAM_ATTACK:
        ctx->attack = 1000.f / (fs * (10.f * value + 1.f));
        return 1;
    case CP100FX_DSP_PARAM_DECAY:
        ctx->decay = 1000.f / (fs * (10.f * value + 10.f));
        return 1;
    default: return 0;
    }
}

static int reset(void *storage)
{
    cp100fx_gate_context_t *ctx = storage;
    ctx->envelope = ctx->gain = ctx->mix = 0.f;
    ctx->opened = ctx->prepared = 0u;
    return 1;
}
static int init(void *storage)
{
    cp100fx_gate_context_t *ctx = storage;
    ctx->enabled = 0u;
    parameter(ctx, CP100FX_DSP_PARAM_THRESHOLD, GATE_DEFAULT_THRESHOLD);
    parameter(ctx, CP100FX_DSP_PARAM_ATTACK, GATE_DEFAULT_ATTACK);
    parameter(ctx, CP100FX_DSP_PARAM_DECAY, GATE_DEFAULT_DECAY);
    ctx->release = expf(-100.f / (float)CP100FX_AUDIO_SAMPLE_RATE_HZ);
    return reset(ctx);
}
static int needs_process(const void *storage)
{
    const cp100fx_gate_context_t *ctx = storage;
    return ctx->enabled || ctx->mix > 0.f;
}

static void sidechain(void *storage, const float *left, const float *right, unsigned int frames)
{
    cp100fx_gate_context_t *ctx = storage;
    unsigned int i, on = ctx->enabled;
    const float th = ctx->threshold, up = ctx->attack, down = ctx->decay;
    const float close = .8f * th;
    const float step = 1.f / 128.f;
    (void)right; /* mono detector never reads ADC R */
    ctx->prepared = 0u;
    if (!frames || frames > CP100FX_AUDIO_BLOCK_FRAMES) return;
    for (i = 0u; i < frames; ++i) {
        float peak;
        if (!on && ctx->mix <= 0.f) {
            ctx->gains[i] = 1.f;
            continue;
        }
        peak = left[i]; if (peak < 0.f) peak = -peak;
        ctx->envelope *= ctx->release;
        if (peak > ctx->envelope) ctx->envelope = peak;
        if (ctx->opened) { if (ctx->envelope < close) ctx->opened = 0u; }
        else if (ctx->envelope >= th) ctx->opened = 1u;
        if (ctx->opened) { ctx->gain += up; if (ctx->gain > 1.f) ctx->gain = 1.f; }
        else { ctx->gain -= down; if (ctx->gain < 0.f) ctx->gain = 0.f; }
        if (on) { ctx->mix += step; if (ctx->mix > 1.f) ctx->mix = 1.f; }
        else { ctx->mix -= step; if (ctx->mix < 0.f) ctx->mix = 0.f; }
        ctx->gains[i] = 1.f + (ctx->gain - 1.f) * ctx->mix;
    }
    if (!on && ctx->mix == 0.f) {
        ctx->envelope = ctx->gain = 0.f;
        ctx->opened = 0u; /* no stale detector when re-enabled after hard OFF */
    }
    ctx->prepared = frames;
}

static int process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_gate_context_t *ctx = storage;
    unsigned int i, changed = 0u;
    if (!ctx->prepared || ctx->prepared != block->frames) { ctx->prepared = 0u; return 0; }
    ctx->prepared = 0u;
    for (i = 0u; i < block->frames; ++i) {
        const float g = ctx->gains[i];
        if (g == 1.f) continue;
        block->left[i] *= g;
        changed = 1u;
    }
    return changed;
}

const cp100fx_dsp_ops_t cp100fx_gate = {
    CP100FX_DSP_MODULE_GATE, CP100FX_DSP_MONO, sizeof(cp100fx_gate_context_t),
    init, reset, needs_process, process, parameter, sidechain
};
