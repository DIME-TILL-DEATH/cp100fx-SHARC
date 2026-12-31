#include "dsp_chain.h"
#include "accel_resource.h"
#include "../modules/nam/nam.h"
#include "../modules/ir/ir.h"
#include "../modules/gate/gate.h"
#include "../memory/fx_pool.h"
#include "../modules/fx_slot.h"
#include "../audio/audio.h"
#include "../config.h"
#include "../modules/nam/pipeline/nam_profile_mode.h"

/* Fixed hardware-backed storage belongs to the chain owner. Keep the
 * established SRAM sections, individual alignment and raw NAM ASM ABI. */
#if !CP100FX_NAM_PROFILE
#pragma align _LONG
static float dm nam_out[32];
#pragma align _LONG
static float dm nam_zero[32];
static cp100fx_nam_context_t nam_ctx = { .nam_out = nam_out, .nam_zero = nam_zero };
static cp100fx_gate_context_t gate_ctx;
#endif
#if CP100FX_IR_AVAILABLE
#pragma section("cp_ir", ZERO_INIT)
#pragma align _LONG
static float ir_coefficients[2][IR_TAPS];
#pragma section("cp_ir", ZERO_INIT)
#pragma align _LONG
static float ir_history[IR_HISTORY];
#pragma section("cp_ir", ZERO_INIT)
#pragma align _LONG
static volatile float ir_output[2][CP100FX_AUDIO_BLOCK_FRAMES];
static cp100fx_ir_context_t ir_ctx = {
    .coefficients = ir_coefficients, .history = ir_history, .output = ir_output
};
#endif

/* Same binding and operations for fixed and assignable modules. Empty
 * slots have no state or callbacks; no graph allocation in audio. */
static cp100fx_dsp_module_t modules[] = {
#if CP100FX_IR_AVAILABLE
    {CP100FX_DSP_MODULE_EQ1, 0, 0, CP100FX_DSP_MONO, 1u, 0u, CP100FX_ASSIGN_OK},
    {CP100FX_DSP_MODULE_FX1, 0, 0, CP100FX_DSP_MONO, 1u, 0u, CP100FX_ASSIGN_OK},
#endif
#if !CP100FX_NAM_PROFILE
    {CP100FX_DSP_MODULE_NAM, &cp100fx_nam, &nam_ctx, CP100FX_DSP_MONO, 0u, 0u, CP100FX_ASSIGN_OK},
    {CP100FX_DSP_MODULE_GATE, &cp100fx_gate, &gate_ctx, CP100FX_DSP_MONO, 0u, 0u, CP100FX_ASSIGN_OK},
#endif
#if CP100FX_IR_AVAILABLE
    {CP100FX_DSP_MODULE_IR, &cp100fx_ir, &ir_ctx, CP100FX_DSP_MONO_STEREO, 0u, 0u, CP100FX_ASSIGN_OK},
    {CP100FX_DSP_MODULE_EQ2, 0, 0, CP100FX_DSP_STEREO, 1u, 0u, CP100FX_ASSIGN_OK},
    {CP100FX_DSP_MODULE_FX2, 0, 0, CP100FX_DSP_STEREO, 1u, 0u, CP100FX_ASSIGN_OK},
    /* Reserved position: no reverb linked or initialized. */
    {CP100FX_DSP_MODULE_RV, 0, 0, CP100FX_DSP_STEREO, 0u, 0u, CP100FX_ASSIGN_OK},
#endif
    {0, 0, 0, 0u, 0u, 0u, 0}
};
#pragma align _LONG
static float left[CP100FX_AUDIO_BLOCK_FRAMES];
#pragma align _LONG
static float right[CP100FX_AUDIO_BLOCK_FRAMES];

/* Only one assignment in flight so memory admission cannot be invalidated
 * by a second foreground request while an old instance fades out.
 * Foreground writes binding only when the ISR has acknowledged QUIESCED.
 * Single core, nonnested audio ISR: no foreground can run inside it. */
enum { BOUND = 0u, RETIRING, QUIESCED };
static cp100fx_dsp_module_t *pending;
static const cp100fx_dsp_ops_t *replacement;

volatile unsigned int cp100fx_dsp_output_clips;
volatile unsigned int cp100fx_dsp_output_invalid;

static cp100fx_dsp_module_t *find_module(unsigned int id)
{
    unsigned int i;
    for (i = 0u; modules[i].id; ++i)
        if (modules[i].id == id) return &modules[i];
    return 0;
}

void *cp100fx_dsp_context(unsigned int id)
{
    cp100fx_dsp_module_t *m = find_module(id);
    return m && m->transition == BOUND ? m->ctx : 0;
}

unsigned int cp100fx_dsp_bound_type(unsigned int id)
{
    const cp100fx_dsp_module_t *m = find_module(id);
    return m && m->ops ? m->ops->type : 0u;
}

int cp100fx_dsp_assign(unsigned int id, const cp100fx_dsp_ops_t *ops)
{
    cp100fx_dsp_module_t *m = find_module(id);
    if (!m || !m->assignable) return CP100FX_ASSIGN_INVALID;
    if (pending) return CP100FX_ASSIGN_BUSY;

    if (ops && (!ops->type || ops->channels != m->channels ||
        !ops->storage_size || !ops->init || !ops->reset ||
        !ops->needs_process || !ops->process || !ops->set_parameter))
        return CP100FX_ASSIGN_INVALID;

    /* A2-Full dedicated EQ positions and mono-only resonance filter.
     * Internal IDs stay distinct from the upcoming zero-based wire slots. */
    if (ops && (id == CP100FX_DSP_MODULE_EQ1 || id == CP100FX_DSP_MODULE_EQ2) &&
        ops->type != CP100FX_FX_TYPE_EQ) return CP100FX_ASSIGN_INVALID;
    /* CLASSIC-only and externally backed spatial modules are not assignable
     * in the current compact A2-Full pool. */
    if (ops && (ops->type == CP100FX_FX_TYPE_PREAMP ||
                ops->type == CP100FX_FX_TYPE_POWER_AMP ||
                ops->type == CP100FX_FX_TYPE_EARLY_REFLECTIONS)) return CP100FX_ASSIGN_INVALID;
    if (ops && ops->type == CP100FX_FX_TYPE_RESONANCE_FILTER &&
        id != CP100FX_DSP_MODULE_FX1) return CP100FX_ASSIGN_INVALID;

    if (m->ops == ops) return m->assignment_result = CP100FX_ASSIGN_OK;

    /* Admission uses the contiguous space after releasing this slot only.
     * Other slots are never relocated or disabled. */
    if (ops && !cp100fx_fx_pool_can_replace(id, ops->storage_size))
        return CP100FX_ASSIGN_NO_MEMORY;

    if (m->ops && !m->ops->set_parameter(m->ctx, CP100FX_DSP_PARAM_ENABLE, 0u))
        return CP100FX_ASSIGN_DISABLE_FAILED;

    replacement = ops;
    pending = m;
    m->assignment_result = CP100FX_ASSIGN_PENDING;
    m->transition = m->ops ? RETIRING : QUIESCED;
    return CP100FX_ASSIGN_PENDING;
}

int cp100fx_dsp_assignment_status(unsigned int id)
{
    cp100fx_dsp_module_t *m = find_module(id);
    return m && m->assignable ? m->assignment_result : CP100FX_ASSIGN_INVALID;
}

void cp100fx_dsp_service(void)
{
    cp100fx_dsp_module_t *m = pending;
    const cp100fx_dsp_ops_t *ops = replacement;
    void *storage;
    int result = CP100FX_ASSIGN_OK;
    if (!m || m->transition != QUIESCED) return;

    /* ISR skips this slot until publication, even if it interrupts init.
     * All currently assignable effects are CPU-only. A future DMA effect
     * must include its DMA ownership in the needs_process idle contract. */
    m->ops = 0;
    m->ctx = 0;
    (void)cp100fx_fx_pool_release(m->id);

    if (ops) {
        storage = cp100fx_fx_pool_allocate(m->id, ops->storage_size);
        if (!storage) result = CP100FX_ASSIGN_NO_MEMORY;
        else if (ops->init(storage) <= 0 || !ops->reset(storage) ||
                 !ops->set_parameter(storage, CP100FX_DSP_PARAM_ENABLE, 0u)) {
            (void)cp100fx_fx_pool_release(m->id);
            result = CP100FX_ASSIGN_INIT_FAILED;
        } else {
            m->ctx = storage;
            m->ops = ops;
        }
    }

    m->assignment_result = result;
    replacement = 0;
    pending = 0;
    m->transition = BOUND; /* publish last: volatile pointer stores precede it */
}

void cp100fx_dsp_chain_init(void)
{
    unsigned int i;
    cp100fx_dsp_output_clips = cp100fx_dsp_output_invalid = 0u;
    pending = 0;
    replacement = 0;
    cp100fx_fx_pool_init();
#if CP100FX_IR_AVAILABLE
    cp100fx_accel_init(0u); /* exclusive until multi-client timing is qualified */
#endif
    for (i = 0u; modules[i].id; ++i) {
        cp100fx_dsp_module_t *m = &modules[i];
        if (m->assignable) {
            m->ops = 0;
            m->ctx = 0;
            m->transition = BOUND;
            m->assignment_result = CP100FX_ASSIGN_OK;
        } else if (m->ops && m->ops->init(m->ctx) > 0) (void)m->ops->reset(m->ctx);
    }
}

int cp100fx_dsp_set_parameter(unsigned int module, unsigned int parameter,
        unsigned int value)
{
    cp100fx_dsp_module_t *m = find_module(module);
    return m && m->transition == BOUND && m->ops &&
           m->ops->set_parameter(m->ctx, parameter, value);
}

static int quantize(float sample)
{
    if (sample >= 8388607.0f) {
        if (sample > 8388607.0f) ++cp100fx_dsp_output_clips;
        return CP100FX_SAMPLE_MAX;
    }
    if (sample <= -8388608.0f) {
        if (sample < -8388608.0f) ++cp100fx_dsp_output_clips;
        return CP100FX_SAMPLE_MIN;
    }
    /* NaN fails both ordered comparisons. Never cast it to int. */
    if (!(sample >= -8388608.0f && sample <= 8388607.0f)) {
        ++cp100fx_dsp_output_invalid;
        return 0;
    }
    return (int)sample;
}

void cp100fx_dsp_chain_process(const int *rx_left, const int *rx_right,
        int *tx_left, int *tx_right, unsigned int frames)
{
    unsigned int i, needed = 0u, changed = 0u;
    unsigned int active[sizeof modules / sizeof modules[0]];
    cp100fx_dsp_block_t block;
    float gain;

    /* A2-Full is mono L through NAM and Gate; R is not read. Expand
     * only at the first stereo-output stage (IR/EQ2/FX2), or final output.
     * The comparative NAM profile keeps its previous stereo dry path. */
    unsigned int stereo = 0u;
    if (frames && frames <= CP100FX_AUDIO_BLOCK_FRAMES) {
#if CP100FX_IR_AVAILABLE
        cp100fx_accel_service(); /* bounded DMA completion and drain, no wait */
#endif
        for (i = 0u; modules[i].id; ++i) {
            cp100fx_dsp_module_t *m = &modules[i];
            const unsigned int phase = m->transition;
            active[i] = phase != QUIESCED && m->ops && m->ops->needs_process(m->ctx);
            /* Only the ISR can acknowledge retirement of a bound slot.
             * A false needs_process means no history or pending resource use. */
            if (phase == RETIRING && !active[i]) m->transition = QUIESCED;
            needed |= active[i];
        }
        if (needed) {
            for (i = 0u; i < frames; ++i)
                left[i] = (float)rx_left[i] * (1.0f / 8388608.0f);
            block.left = left;
            block.right = 0;
            block.frames = frames;
            for (i = 0u; modules[i].id; ++i) {
                const cp100fx_dsp_module_t *m = &modules[i];
                if (active[i] && m->ops->sidechain) {
                    /* A2-Full has only raw ADC L input. Gate is currently
                     * the sole sidechain consumer; never synthesize R. */
                    m->ops->sidechain(m->ctx, left, 0, frames);
                }
            }
            for (i = 0u; modules[i].id; ++i) {
                const cp100fx_dsp_module_t *m = &modules[i];
                if (!active[i]) continue;
                if (m->ops->channels != CP100FX_DSP_MONO && !stereo) {
                    unsigned int j;
                    for (j = 0u; j < frames; ++j) right[j] = left[j];
                    stereo = 1u;
                }
                block.right = m->ops->channels == CP100FX_DSP_MONO ? 0 : right;
                if (m->ops->process(m->ctx, &block) > 0) changed = 1u;
            }
        }
    }
    if (!changed) {
#if CP100FX_NAM_PROFILE
        cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, frames);
#else
        (void)rx_right;
        cp100fx_process_mono_block(rx_left, tx_left, tx_right, frames);
#endif
        return;
    }
    /* Same wet scale as the proven listening path. Only one quantization
     * and master/expression gain, after all effects. */
    gain = (float)cp100fx_get_effective_volume() * (8388608.0f / 127.0f);
    if (stereo) {
        for (i = 0u; i < frames; ++i) {
            tx_left[i] = quantize(left[i] * gain);
            tx_right[i] = quantize(right[i] * gain);
        }
    } else {
        const unsigned int clips = cp100fx_dsp_output_clips;
        const unsigned int invalid = cp100fx_dsp_output_invalid;
        for (i = 0u; i < frames; ++i)
            tx_left[i] = tx_right[i] = quantize(left[i] * gain);
        /* Counters count DAC channel samples, including duplicate mono. */
        cp100fx_dsp_output_clips += cp100fx_dsp_output_clips - clips;
        cp100fx_dsp_output_invalid += cp100fx_dsp_output_invalid - invalid;
    }
}
