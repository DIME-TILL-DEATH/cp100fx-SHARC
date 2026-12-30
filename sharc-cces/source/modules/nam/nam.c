#include "nam.h"
#include "../../config.h"
#include "pipeline/nam_profile_mode.h"

#if !CP100FX_NAM_PROFILE
#include <stdint.h>
#ifndef CP100FX_NAM_MODE1_READ
#include <sysreg.h>
#define CP100FX_NAM_MODE1_READ() ((unsigned int)sysreg_read(sysreg_MODE1))
#endif
#include "pipeline/nam_pipeline_loader.h"

#if CP100FX_NAM_AUDIO_TEST
#if !defined(DEV_BOARD) || CP100FX_AUDIO_BLOCK_FRAMES != 32
#error Baked NAM audio test requires DEV_BOARD and 32 frames
#endif
/* Host regression supplies a synthetic fixture and a stub kernel. */
#ifndef NAM_AUDIO_FIXTURE_CRC
#include "fixtures/nam_audio_fixture.h"
#endif
#endif

extern const float dm *NAM_IN;
extern float dm *NAM_OUT;
extern unsigned long NAM_N[2];
extern void nam_reset_c(void);
extern void nam_process_c(void);

static int nam_fault(cp100fx_nam_context_t *ctx, int code)
{
    ctx->status = code;
    ctx->state = CP100FX_NAM_FAULT;
    ctx->warm_remaining = ctx->mix_steps = 0u;
    return 0;
}

static int nam_run(cp100fx_nam_context_t *ctx, const float dm *input)
{
    unsigned int i;
    union { float value; uint32_t bits; } sample;
    unsigned int before = CP100FX_NAM_MODE1_READ();
    NAM_IN = input;
    NAM_OUT = ctx->nam_out;
    NAM_N[0] = 32u;
    nam_process_c();
    ctx->mode1_before = before;
    ctx->mode1_after = CP100FX_NAM_MODE1_READ();
    if (before != ctx->mode1_after) return nam_fault(ctx, -4);
    for (i = 0u; i < 32u; ++i) {
        sample.value = ctx->nam_out[i];
        if ((sample.bits & 0x7f800000u) == 0x7f800000u) return nam_fault(ctx, -3);
    }
    return 1;
}

static int nam_module_init(void *storage)
{
    cp100fx_nam_context_t *ctx = storage;
    ctx->status = 0;
    ctx->crc = ctx->blocks = 0u;
    ctx->mode1_before = ctx->mode1_after = 0u;
    ctx->enable_request = ctx->bypass = 0u;
    ctx->state = CP100FX_NAM_OFF;
    ctx->warm_remaining = ctx->mix_steps = 0u;
#if CP100FX_NAM_AUDIO_TEST
    {
        unsigned long dm *image = nam_pipeline_staging();
        unsigned int i;
        int result;
        ctx->status = 1;
        if (!image) { nam_fault(ctx, -1); return -1; }
        for (i = 0u; i < NAM_N2P1_WORDS; ++i) image[i] = nam_audio_image[i];
        ctx->crc = image[6];
        if (image[6] != NAM_AUDIO_FIXTURE_CRC) { nam_fault(ctx, -2); return -1; }
        result = nam_pipeline_load(image, NAM_N2P1_WORDS);
        if (result) { nam_fault(ctx, -10 - result); return -1; }
        return 1;
    }
#else
    /* The SD loader publishes the first model after audio starts. */
    return 0;
#endif
}

static int nam_module_reset(void *storage)
{
    cp100fx_nam_context_t *ctx = storage;
    unsigned int i, block, before;
    if (ctx->status != 1 && ctx->status != 2) return 0;
    before = CP100FX_NAM_MODE1_READ();
    nam_reset_c();
    if (before != CP100FX_NAM_MODE1_READ()) return nam_fault(ctx, -4);
    for (i = 0u; i < 32u; ++i) ctx->nam_zero[i] = 0.0f;
    /* Only while DMA stopped. Preserve the proven startup zero prewarm. */
    for (block = 0u; block < CP100FX_NAM_WARM_BLOCKS; ++block)
        if (!nam_run(ctx, ctx->nam_zero)) return 0;
    ctx->status = 2;
    ctx->enable_request = 1u;
    ctx->state = CP100FX_NAM_ACTIVE;
    ctx->warm_remaining = 0u;
    ctx->mix_steps = CP100FX_NAM_FADE_BLOCKS;
    return 1;
}

static int nam_needs_process(const void *storage)
{
    const cp100fx_nam_context_t *ctx = storage;
    return ctx->status == 2 &&
        (ctx->enable_request ||
         ctx->state != CP100FX_NAM_OFF);
}

static int nam_parameter(void *storage, unsigned int parameter, unsigned int value)
{
    cp100fx_nam_context_t *ctx = storage;
    if (value > 1u) return 0;
    switch (parameter) {
    case CP100FX_DSP_PARAM_ENABLE:
        ctx->enable_request = value; return 1;
    case CP100FX_DSP_PARAM_MONITOR:
        ctx->bypass = value; return 1;
    case CP100FX_DSP_PARAM_INPUT:
        return value == 0u; /* production mono L only */
    default: return 0;
    }
}

static int nam_module_process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_nam_context_t *ctx = storage;
    unsigned int i, enable, monitor, state, next_mix;
    const float dm *src;
    float alpha, delta;
    if (ctx->status != 2) return 0;
    if (block->frames != 32u) { nam_fault(ctx, -5); return -1; }

    /* Read requests once at block boundary, no foreground writes to history. */
    enable = ctx->enable_request != 0u;
    monitor = ctx->bypass != 0u;
    src = block->left;
    state = ctx->state;

    if (!enable && !ctx->mix_steps) {
        ctx->warm_remaining = 0u;
        ctx->state = CP100FX_NAM_OFF;
        return 0;
    }
    if (enable && state == CP100FX_NAM_OFF) {
        /* FIR/dilated feed-forward finite history: 7168 live samples replace
         * all stale history before wet returns. No runtime raw reset, no
         * foreground IRQ-masked calls and no second instance. */
        ctx->warm_remaining = CP100FX_NAM_WARM_BLOCKS;
        state = CP100FX_NAM_WARMING;
    }
    if (!nam_run(ctx, src)) return -1; /* block untouched on fault */
    ++ctx->blocks;

    if (state == CP100FX_NAM_WARMING) {
        if (--ctx->warm_remaining == 0u)
            ctx->state = CP100FX_NAM_FADING_IN;
        else
            ctx->state = CP100FX_NAM_WARMING;
        return 0; /* mono dry while rebuilding history */
    }

    /* Full wet or mono L dry monitor, one mono model.
     * Read target before overwriting the input plane. */
    if (enable && ctx->mix_steps == CP100FX_NAM_FADE_BLOCKS) {
        for (i = 0u; i < 32u; ++i) {
            float target = monitor ? src[i] : ctx->nam_out[i];
            block->left[i] = target;
        }
        ctx->state = CP100FX_NAM_ACTIVE;
        return 1;
    }

    next_mix = enable ? ctx->mix_steps + 1u : ctx->mix_steps - 1u;
    alpha = (float)ctx->mix_steps * (1.0f / CP100FX_NAM_FADE_BLOCKS);
    delta = enable ? (1.0f / 128.0f) : (-1.0f / 128.0f);
    for (i = 0u; i < 32u; ++i) {
        float target = monitor ? src[i] : ctx->nam_out[i];
        float l = block->left[i];
        alpha += delta;
        block->left[i] = l + (target - l) * alpha;
    }
    ctx->mix_steps = next_mix;
    ctx->state = enable ?
        (ctx->mix_steps == CP100FX_NAM_FADE_BLOCKS ? CP100FX_NAM_ACTIVE : CP100FX_NAM_FADING_IN) :
        (ctx->mix_steps ? CP100FX_NAM_FADING_OUT : CP100FX_NAM_OFF);
    return 1;
}

const cp100fx_dsp_ops_t cp100fx_nam = {
    CP100FX_DSP_MODULE_NAM, CP100FX_DSP_MONO, sizeof(cp100fx_nam_context_t),
    nam_module_init, nam_module_reset,
    nam_needs_process, nam_module_process, nam_parameter, 0
};
#else
#if CP100FX_NAM_AUDIO_TEST
#error Baked NAM audio and comparison profile are mutually exclusive
#endif
#endif

#if !CP100FX_NAM_PROFILE
/* Single core. Once disabled and OFF, no interrupt can start inference
 * before publication. A fault also leaves the kernel idle with zero mix. */
int nam_acquire_model(cp100fx_nam_context_t *ctx)
{
    if (ctx->enable_request) return 0;
    if (ctx->state != CP100FX_NAM_OFF &&
        ctx->state != CP100FX_NAM_FAULT) return 0;
    ctx->status = 1;
    return 1;
}

void nam_publish_model(cp100fx_nam_context_t *ctx, int valid, unsigned int crc)
{
    if (!valid) { nam_fault(ctx, -6); return; }
    ctx->crc = crc;
    ctx->blocks = 0;
    ctx->bypass = 0;
    ctx->state = CP100FX_NAM_OFF;
    ctx->enable_request = 1;
    /* Publish last. The next normal audio block starts live warmup. */
    ctx->status = 2;
}
#endif
