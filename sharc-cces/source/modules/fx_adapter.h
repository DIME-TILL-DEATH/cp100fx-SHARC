/* Private context-based adapter implementation. No module singleton.
 * The including module defines FX_NAME/FX_TYPE_ID and its typed context.
 * Caller owns storage; the same operations may serve multiple instances.
 * Single foreground publisher / nonnested audio ISR. */
#include "../dsp/dsp_chain.h"
#include "../config.h"
#include <float.h>

#define FX_CAT0(a,b) a##b
#define FX_CAT(a,b) FX_CAT0(a,b)
#define FX_TYPE FX_CAT(fx_,FX_NAME)
#define FX_CONTROLS FX_CAT(FX_TYPE,_controls)
#define FX_PREPARE FX_CAT(FX_TYPE,_prepare)
#if FX_MONO
#define FX_IMPL FX_CAT(FX_TYPE,_mono)
#define FX_CONTEXT FX_CAT(FX_CAT(cp100fx_,FX_NAME),_mono_instance_t)
#define FX_OPS FX_CAT(FX_CAT(cp100fx_,FX_NAME),_mono)
#define FX_CHANNELS CP100FX_DSP_MONO
#else
#define FX_IMPL FX_TYPE
#define FX_CONTEXT FX_CAT(FX_CAT(cp100fx_,FX_NAME),_instance_t)
#define FX_OPS FX_CAT(FX_CAT(cp100fx_,FX_NAME),_stereo)
#define FX_CHANNELS CP100FX_DSP_STEREO
#endif
#define FX_API(suffix) FX_CAT(FX_IMPL,suffix)
#define FX_FN(suffix) FX_CAT(FX_OPS,suffix)

static int FX_FN(_init)(void *storage)
{
    FX_CONTEXT *ctx = (FX_CONTEXT *)storage;
    FX_CONTROLS initial;
    FX_API(_init)(&ctx->instance);
    FX_API(_get_controls)(&ctx->instance,&initial);
    ctx->snapshots[0] = initial;
    ctx->snapshots[1] = initial;
    ctx->generation = ctx->applied = ctx->enabled = ctx->fault = 0u;
    ctx->initialized = 1u;
    return 1;
}

static int FX_FN(_reset)(void *storage)
{
    FX_CONTEXT *ctx = (FX_CONTEXT *)storage;
    if (!ctx->initialized) return 0;
    FX_API(_reset)(&ctx->instance);
    ctx->fault = 0u;
    return 1;
}

static int FX_FN(_needs_process)(const void *storage)
{
    const FX_CONTEXT *ctx = (const FX_CONTEXT *)storage;
    return ctx->initialized && !ctx->fault &&
           (ctx->enabled || ctx->instance.sw.mix > 0.f);
}

static int FX_FN(_parameter)(void *storage, unsigned int id, unsigned int value)
{
    FX_CONTEXT *ctx = (FX_CONTEXT *)storage;
    unsigned int local, next;
    FX_CONTROLS prepared;
    if (!ctx->initialized) return 0;

    if (id == CP100FX_DSP_PARAM_ENABLE) {
        /* A faulted effect is already idle; allow explicit disable so
         * its slot can retire and reclaim storage, never re-enable it. */
        if (value > 1u || (value && ctx->fault)) return 0;
        ctx->enabled = value;
        return 1;
    }

    if (ctx->fault) return 0;
    if (id >= CP100FX_DSP_PARAM_FX_BASE && id < CP100FX_DSP_PARAM_FX_BASE + 32u)
        local = id - CP100FX_DSP_PARAM_FX_BASE;
    else if (id == CP100FX_DSP_PARAM_FX_TIME_MS) local = FX_TIME_MS;
    else if (id == CP100FX_DSP_PARAM_FX_FREQUENCY_HZ) local = FX_FREQUENCY_HZ;
    else return 0;

    next = ctx->generation + 1u;
    prepared = ctx->snapshots[ctx->generation & 1u];
    if (!FX_PREPARE(&prepared,local,value)) return 0;

    ctx->snapshots[next & 1u] = prepared;
    ctx->generation = next; /* publish last; slot writes are volatile */
    return 1;
}

static int FX_FN(_process)(void *storage, cp100fx_dsp_block_t *block)
{
    FX_CONTEXT *ctx = (FX_CONTEXT *)storage;
    unsigned int i, current;
    int result;
    float left[CP100FX_AUDIO_BLOCK_FRAMES];
#if !FX_MONO
    float right[CP100FX_AUDIO_BLOCK_FRAMES];
#endif

    if (!FX_FN(_needs_process)(ctx)) return 0;
    if (!block || !block->left ||
#if FX_MONO
        block->right ||
#else
        !block->right || block->left == block->right ||
#endif
        !block->frames || block->frames > CP100FX_AUDIO_BLOCK_FRAMES) {
        ctx->fault = 1u;
        return -1;
    }

    current = ctx->generation;
    if (current != ctx->applied) {
        FX_CONTROLS controls = ctx->snapshots[current & 1u];
        FX_API(_apply)(&ctx->instance,&controls);
        ctx->applied = current;
    }
    ctx->instance.sw.enabled = ctx->enabled;

    for (i = 0u; i < block->frames; ++i) {
        left[i] = block->left[i];
#if !FX_MONO
        right[i] = block->right[i];
#endif
    }

#if FX_MONO
    result = FX_API(_process)(&ctx->instance,left,block->frames);
#else
    {
        fx_block work = {left,right,block->frames};
        result = FX_API(_process)(&ctx->instance,work);
    }
#endif
    if (result < 0) { ctx->fault = 1u; return -1; }
    if (!result) return 0;

    for (i = 0u; i < block->frames; ++i) {
        if (!(left[i] >= -FLT_MAX && left[i] <= FLT_MAX
#if !FX_MONO
              && right[i] >= -FLT_MAX && right[i] <= FLT_MAX
#endif
              )) {
            ctx->fault = 1u;
            return -1;
        }
    }

    for (i = 0u; i < block->frames; ++i) {
        block->left[i] = left[i];
#if !FX_MONO
        block->right[i] = right[i];
#endif
    }
    return 1;
}

/* Separate compiled callbacks and context sizes; mono scratch is one plane. */
const cp100fx_dsp_ops_t FX_OPS = {
    FX_TYPE_ID, FX_CHANNELS, sizeof(FX_CONTEXT),
    FX_FN(_init), FX_FN(_reset), FX_FN(_needs_process), FX_FN(_process), FX_FN(_parameter), 0
};

#undef FX_FN
#undef FX_CHANNELS
#undef FX_OPS
#undef FX_IMPL
#undef FX_PREPARE
#undef FX_MONO
#undef FX_CONTEXT
#undef FX_CONTROLS
#undef FX_API
#undef FX_TYPE
#undef FX_CAT
#undef FX_CAT0
#undef FX_TYPE_ID
#undef FX_NAME
