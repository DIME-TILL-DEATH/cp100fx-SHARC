#include "ir.h"
#if CP100FX_IR_AVAILABLE
#include "../../dsp/accel_resource.h"
#include "../../control/wire.h"
#include <float.h>
#include <math.h>

#define FRAMES CP100FX_AUDIO_BLOCK_FRAMES
#if CP100FX_AUDIO_BLOCK_FRAMES != 32
#error IR FIRA requires 32 frame blocks
#endif
#define HISTORY IR_HISTORY
#define WARM_BLOCKS ((HISTORY + FRAMES - 1u) / FRAMES)
#define FADE_FRAMES 128u
#define NORM_MAX_GAIN 16.0f /* +24.08 dB; do not amplify near-silence without bound */

/* Squared user volume; bank normalization is applied separately. */
static float volume_gain(unsigned int value)
{
    const float v = (float)value * (1.0f / IR_MAX);
    return v * v;
}

static int ir_fault(cp100fx_ir_context_t *ctx, unsigned int reason)
{
    /* Capture the failure status before abort reads the completion latch again. */
    ctx->ir_fault_reason = reason;
    ctx->ir_fault_fira_status = cp100fx_accel_last_status();
    cp100fx_accel_fault(ctx->accel);
    ctx->inflight = ctx->mix = ctx->ir_warm_remaining = ctx->swap_fade_in = 0u;
    ++ctx->ir_misses;
    ctx->ir_state = IR_FAULT; /* no buffer reuse after unqualified abort */
    return -1;
}
static int init(void *storage)
{
    cp100fx_ir_context_t *ctx = storage;
    ctx->accel=0u;
    ctx->valid = ctx->active_bank = ctx->swap_request = 0u;
    ctx->stage_bank = ctx->stage_ticket = ctx->next_ticket = ctx->stage_count = ctx->stage_ready = 0u;
    ctx->stage_energy = 0.0f;
    ctx->bank_normalization[0] = ctx->bank_normalization[1] = 1.0f;
    ctx->bank_ticket[0] = ctx->bank_ticket[1] = 0u;
    ctx->enable_request = 0u;
    ctx->volume_request = IR_DEFAULT_VOLUME;
    ctx->pan_request = IR_CENTER;
    ctx->ir_state = IR_OFF;
    ctx->ir_jobs = ctx->ir_misses = ctx->ir_fault_reason = ctx->ir_fault_fira_status = 0u;
    ctx->cursor = ctx->inflight = ctx->mix = ctx->out_index = ctx->ir_warm_remaining = ctx->swap_fade_in = 0u;
    ctx->gain_l = ctx->gain_r = volume_gain(IR_DEFAULT_VOLUME);
    return 1;
}
static int reset(void *storage) { (void)storage; return 1; } /* init already resets metadata; warmup fills SRAM */
static int needs_process(const void *storage)
{
    const cp100fx_ir_context_t *ctx = storage;
    return ctx->ir_state != IR_FAULT &&
           (ctx->accel || ctx->swap_request || (ctx->valid && (ctx->enable_request || ctx->ir_state != IR_OFF)));
}
static int parameter(void *storage, unsigned int id, unsigned int value)
{
    cp100fx_ir_context_t *ctx = storage;
    if (id == CP100FX_DSP_PARAM_ENABLE && value <= 1u) {
        ctx->enable_request = value; return 1;
    }
    if (id == CP100FX_DSP_PARAM_VOLUME && value <= IR_MAX) {
        ctx->volume_request = value; return 1;
    }
    if (id == CP100FX_DSP_PARAM_PAN && value <= IR_MAX) {
        ctx->pan_request = value; return 1;
    }
    return 0;
}
unsigned int ir_stage_begin(cp100fx_ir_context_t *ctx)
{
    if (ctx->stage_ticket || ctx->swap_request || ctx->ir_state == IR_FAULT) return 0u;

    ctx->stage_bank = ctx->active_bank ^ 1u;
    if (++ctx->next_ticket == 0u) ++ctx->next_ticket;
    ctx->stage_ticket = ctx->next_ticket;
    ctx->stage_count = ctx->stage_ready = 0u;
    ctx->stage_energy = 0.0f;
    return ctx->stage_ticket;
}

void ir_stage_abort(cp100fx_ir_context_t *ctx, unsigned int ticket)
{
    if (ticket && ticket == ctx->stage_ticket) {
        ctx->stage_ticket = ctx->stage_count = ctx->stage_ready = 0u;
        ctx->stage_energy = 0.0f;
    }
}

int ir_stage_write(cp100fx_ir_context_t *ctx, unsigned int ticket, const float *samples, unsigned int count)
{
    unsigned int i;
    float energy = ctx->stage_energy;
    if (!ticket || ticket != ctx->stage_ticket || ctx->stage_ready ||
        ctx->ir_state == IR_FAULT || !samples || !count ||
        count > IR_TAPS - ctx->stage_count) return 0;

    /* Accumulate energy in the same pass that writes the inactive bank.
     * Reject non-finite RAM input or energy overflow, without publication. */
    for (i = 0u; i < count; ++i) {
        const float h = samples[i];
        if (!(h >= -FLT_MAX && h <= FLT_MAX)) {
            ir_stage_abort(ctx, ticket);
            return 0;
        }
        energy += h * h;
        if (!(energy <= FLT_MAX)) {
            ir_stage_abort(ctx, ticket);
            return 0;
        }
        ctx->coefficients[ctx->stage_bank][ctx->stage_count + i] = h;
    }

    ctx->stage_count += count;
    ctx->stage_energy = energy;
    return 1;
}

int ir_stage_finish(cp100fx_ir_context_t *ctx, unsigned int ticket)
{
    float gain;
    if (!ticket || ticket != ctx->stage_ticket || ctx->stage_ready ||
        ctx->stage_count != IR_TAPS || ctx->ir_state == IR_FAULT) return 0;

    /* Zero IR remains silent. Avoid sqrt/division for tiny energy and cap
     * the gain, not the original PCM or the user's Volume control. */
    if (ctx->stage_energy == 0.0f) gain = 1.0f;
    else if (ctx->stage_energy <= 1.0f / (NORM_MAX_GAIN * NORM_MAX_GAIN))
        gain = NORM_MAX_GAIN;
    else gain = 1.0f / sqrtf(ctx->stage_energy);

    ctx->bank_normalization[ctx->stage_bank] = gain;
    ctx->stage_ready = 1u;
    return 1;
}

int ir_stage_activate(cp100fx_ir_context_t *ctx, unsigned int ticket)
{
    if (!ticket || ticket != ctx->stage_ticket || !ctx->stage_ready ||
        ctx->swap_request || ctx->ir_state == IR_FAULT) return 0;

    ctx->bank_ticket[ctx->stage_bank] = ticket;
    ctx->stage_ticket = ctx->stage_count = ctx->stage_ready = 0u;
    ctx->enable_request = 1u;
    ctx->swap_request = ctx->stage_bank + 1u; /* publish last: coefficients, gain and ticket are ready */
    return 1;
}

int ir_activation_status(cp100fx_ir_context_t *ctx, unsigned int ticket)
{
    unsigned int pending;
    if (!ticket || ctx->ir_state == IR_FAULT) return -1;

    pending = ctx->swap_request;
    if (pending) return ctx->bank_ticket[pending - 1u] == ticket ? 0 : -1;
    if (!ctx->valid || ctx->bank_ticket[ctx->active_bank] != ticket) return -1;
    return ctx->ir_state == IR_ACTIVE || (!ctx->enable_request && ctx->ir_state == IR_OFF);
}

static void off(cp100fx_ir_context_t *ctx)
{
    if(ctx->accel){(void)cp100fx_accel_retire(ctx->accel);ctx->accel=0u;}
    ctx->ir_state = IR_OFF;
    ctx->ir_warm_remaining = ctx->mix = ctx->swap_fade_in = 0u;
    if (ctx->swap_request) {
        ctx->active_bank = ctx->swap_request - 1u;
        ctx->valid = 1u;
        ctx->swap_request = 0u; /* last; inactive active_bank is now safe for foreground */
    }
}
static int submit(cp100fx_ir_context_t *ctx, const float *left)
{
    unsigned int i;
    for (i = 0u; i < FRAMES; ++i) {
        ctx->history[ctx->cursor] = left[i];
        if (++ctx->cursor == HISTORY) ctx->cursor = 0u;
    }
    if (ctx->ir_warm_remaining && --ctx->ir_warm_remaining) return 1;
    ctx->out_index ^= 1u;
    const cp100fx_accel_job_t job={ctx->coefficients[ctx->active_bank],ctx->history,ctx->output[ctx->out_index],IR_TAPS,HISTORY,ctx->cursor,FRAMES};
    if (!cp100fx_accel_submit(ctx->accel,&job)) return 0;
    ctx->inflight = 1u;
    ++ctx->ir_jobs;
    return 1;
}
static int process(void *storage, cp100fx_dsp_block_t *block)
{
    cp100fx_ir_context_t *ctx = storage;
    unsigned int i, ready = ctx->inflight, previous = ctx->out_index, enable, next;
    unsigned int fade_in = ctx->swap_fade_in, fade_out = 0u;
    float target_l, target_r, dl, dr, v, pan, normalization;
    if (block->frames != FRAMES) return ir_fault(ctx, IR_FAULT_BLOCK_SIZE);
    if (ctx->inflight) {
        if (cp100fx_accel_poll(ctx->accel) != 1) return ir_fault(ctx, IR_FAULT_DMA_DEADLINE); /* deadline miss, never spin */
        ctx->inflight = 0u;
        for (i = 0u; i < FRAMES; ++i) {
            v = ctx->output[previous][i];
            if (!(v >= -FLT_MAX && v <= FLT_MAX)) return ir_fault(ctx, IR_FAULT_NONFINITE);
        }
    }
    /* Complete the wet-only swap before acting on a concurrent disable.
     * A cold/off activation still needs real input history. */
    enable = ctx->enable_request || fade_in;
    if (!enable && !ctx->mix) {
        off(ctx);
        return 0;
    }
    if (ctx->ir_state == IR_OFF) {
        /* Publish pending initial bank without releasing a waiting claim. */
        if(ctx->swap_request){
            ctx->active_bank=ctx->swap_request-1u;ctx->valid=1u;ctx->swap_request=0u;
        }
        if(!ctx->accel){
            const cp100fx_accel_request_t req={CP100FX_DSP_MODULE_IR,CP100FX_ACCEL_FIR,IR_TAPS,FRAMES,49604u};
            ctx->accel=cp100fx_accel_request(&req);
            if(!ctx->accel)return ir_fault(ctx,IR_FAULT_DMA_SUBMIT);
        }
        if(cp100fx_accel_status(ctx->accel)==CP100FX_ACCEL_WAIT)return 0;
        if(cp100fx_accel_status(ctx->accel)!=CP100FX_ACCEL_GRANTED)return ir_fault(ctx,IR_FAULT_DMA_SUBMIT);
        ctx->cursor = 0u;
        ctx->ir_warm_remaining = WARM_BLOCKS;
        ctx->ir_state = IR_WARMING;
    }
    if (!ready) {
        if (!submit(ctx, block->left)) return ir_fault(ctx, IR_FAULT_DMA_SUBMIT);
        return 0;
    }
    /* Use the bank that produced the completed output, not the bank
     * about to be submitted. Its gain stays fixed throughout this block. */
    normalization = ctx->bank_normalization[ctx->active_bank];

    /* The previous DMA has completed. During a live swap, retain the
     * circular history and use exactly one FIRA job per block. Fade the
     * last old wet block to zero while submitting the new bank; fade up
     * its first wet block on the next callback. Never mix in dry. */
    if (enable && ctx->ir_state == IR_ACTIVE && ctx->swap_request && !fade_in) {
        ctx->active_bank = ctx->swap_request - 1u;
        fade_out = 1u;
        ctx->swap_fade_in = 1u;
    }

    next = enable ? (ctx->mix < FADE_FRAMES ? ctx->mix + FRAMES : ctx->mix) : ctx->mix - FRAMES;
    if (next && !submit(ctx, block->left)) return ir_fault(ctx, IR_FAULT_DMA_SUBMIT);

    /* One word per scalar request; interpolate gain over a block. Center
     * is 63, independent pan attenuation either side. */
    v = volume_gain(ctx->volume_request);
    pan = (float)((int)ctx->pan_request - IR_CENTER);
    target_l = v * (pan > 0.0f ? 1.0f - pan * (1.0f / 64.0f) : 1.0f);
    target_r = v * (pan < 0.0f ? 1.0f + pan * (1.0f / 63.0f) : 1.0f);
    /* Fold bank normalization into the existing per-block gain ramp.
     * Retain the unnormalized Volume/Pan targets across bank switches. */
    dl = (target_l - ctx->gain_l) * (normalization / FRAMES);
    dr = (target_r - ctx->gain_r) * (normalization / FRAMES);
    ctx->gain_l *= normalization;
    ctx->gain_r *= normalization;
    for (i = 0u; i < FRAMES; ++i) {
        float a = (float)(enable ? (ctx->mix < FADE_FRAMES ? ctx->mix + i + 1u : ctx->mix) :
                                ctx->mix - i - 1u) * (1.0f / FADE_FRAMES);
        float y = ctx->output[previous][i];
        if (fade_out) y *= (float)(FRAMES - i - 1u) * (1.0f / FRAMES);
        else if (fade_in) y *= (float)(i + 1u) * (1.0f / FRAMES);
        ctx->gain_l += dl; ctx->gain_r += dr;
        block->left[i] += (y * ctx->gain_l - block->left[i]) * a;
        block->right[i] += (y * ctx->gain_r - block->right[i]) * a;
    }
    ctx->gain_l = target_l; ctx->gain_r = target_r;
    ctx->mix = next;
    if (!ctx->mix) off(ctx);
    else ctx->ir_state = enable ? (ctx->mix == FADE_FRAMES ? IR_ACTIVE : IR_FADING_IN) : IR_FADING_OUT;

    if (fade_in) {
        ctx->swap_fade_in = 0u;
        ctx->swap_request = 0u; /* last: foreground may now reuse old bank */
    }
    return 1;
}
const cp100fx_dsp_ops_t cp100fx_ir = {
    CP100FX_DSP_MODULE_IR, CP100FX_DSP_MONO_STEREO, sizeof(cp100fx_ir_context_t),
    init, reset, needs_process, process, parameter, 0
};
#endif
