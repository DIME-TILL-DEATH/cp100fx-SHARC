#include "dsp_chain.h"
#include "dsp_nam.h"
#include "effects/dsp_fx.h"
#include "../audio/audio.h"
#include "../config.h"
#include "../nam/pipeline/nam_profile_mode.h"

/* Fixed order, no runtime allocation or graph edits. Add module descriptors
 * here as their resource and channel contracts are implemented. */
static const cp100fx_dsp_module_t *const modules[] = {
#if !CP100FX_NAM_PROFILE
#if CP100FX_FX_GATE
    &cp100fx_dsp_gate,
#endif
#if CP100FX_FX_SLOTS
    &cp100fx_dsp_fx_pre,
#endif
#if CP100FX_FX_HOST_EXTENDED
    &cp100fx_dsp_preamp,
    &cp100fx_dsp_power_amp,
    &cp100fx_dsp_presence,
#endif
    &cp100fx_dsp_nam,
#if CP100FX_FX_HOST_EXTENDED
    &cp100fx_dsp_cabinet,
#endif
#if CP100FX_FX_SLOTS
    &cp100fx_dsp_fx_post,
#endif
#if CP100FX_FX_HOST_EXTENDED
    &cp100fx_dsp_master_eq,
    &cp100fx_dsp_spatial,
    &cp100fx_dsp_tremolo,
    &cp100fx_dsp_output,
#endif
#endif
    0
};
#pragma align _LONG
static float left[CP100FX_AUDIO_BLOCK_FRAMES];
#pragma align _LONG
static float right[CP100FX_AUDIO_BLOCK_FRAMES];

volatile unsigned int cp100fx_dsp_output_clips;
volatile unsigned int cp100fx_dsp_output_invalid;

void cp100fx_dsp_chain_init(void)
{
    unsigned int i;
    cp100fx_dsp_output_clips = cp100fx_dsp_output_invalid = 0u;
    for (i = 0u; modules[i]; ++i) {
        if (modules[i]->init() > 0) (void)modules[i]->reset();
    }
}

int cp100fx_dsp_set_parameter(unsigned int module, unsigned int parameter,
        unsigned int value)
{
    unsigned int i;
    for (i = 0u; modules[i]; ++i)
        if (modules[i]->id == module)
            return modules[i]->set_parameter(parameter, value);
    return 0;
}

void cp100fx_dsp_chain_service(void)
{
#if !CP100FX_NAM_PROFILE
#if CP100FX_FX_GATE
    cp100fx_fx_gate_service();
#endif
#if CP100FX_FX_SLOTS
    cp100fx_fx_slots_service();
#endif
#if CP100FX_FX_HOST_EXTENDED
    cp100fx_fx_extended_service();
    cp100fx_fx_spatial_service();
#endif
#endif
}
unsigned cp100fx_fx_status(unsigned module)
{
    (void)module;
#if !CP100FX_NAM_PROFILE
#if CP100FX_FX_GATE
    if(module==CP100FX_DSP_MODULE_GATE)return cp100fx_fx_gate_status();
#endif
#if CP100FX_FX_SLOTS
    if(module==CP100FX_DSP_MODULE_FX_PRE||module==CP100FX_DSP_MODULE_FX_POST)
        return cp100fx_fx_slots_status(module);
#endif
#if CP100FX_FX_HOST_EXTENDED
    if(module==CP100FX_DSP_MODULE_SPATIAL)return cp100fx_fx_spatial_status();
    return cp100fx_fx_extended_status(module);
#endif
#endif
    return CP100FX_FX_OFF;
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
    cp100fx_dsp_block_t block;
    float gain;

    /* DMA always passes fixed-size distinct input/output arrays. Preserve
     * the legacy bounded integer path for no effects or unsupported size. */
    if (frames && frames <= CP100FX_AUDIO_BLOCK_FRAMES) {
        for (i = 0u; modules[i]; ++i)
            if (modules[i]->needs_process()) { needed = 1u; break; }
        if (needed) {
            for (i = 0u; i < frames; ++i) {
                left[i] = (float)rx_left[i] * (1.0f / 8388608.0f);
                right[i] = (float)rx_right[i] * (1.0f / 8388608.0f);
            }
            block.left = left;
            block.right = right;
            block.frames = frames;
            for (i = 0u; modules[i]; ++i) {
                if (modules[i]->needs_process() &&
                    modules[i]->process(&block) > 0) changed = 1u;
            }
        }
    }
    if (!changed) {
        cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, frames);
        return;
    }
    /* Same wet scale as the proven listening path. Only one quantization
     * and master/expression gain, after all effects. */
    gain = (float)cp100fx_get_effective_volume() * (8388608.0f / 127.0f);
    for (i = 0u; i < frames; ++i) {
        tx_left[i] = quantize(left[i] * gain);
        tx_right[i] = quantize(right[i] * gain);
    }
}
