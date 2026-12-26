#include "dsp_nam.h"
#include "../config.h"
#include "../nam/pipeline/nam_profile_mode.h"

#if !CP100FX_NAM_PROFILE
#include <stdint.h>
#ifndef CP100FX_NAM_MODE1_READ
#include <sysreg.h>
#define CP100FX_NAM_MODE1_READ() ((unsigned int)sysreg_read(sysreg_MODE1))
#endif
#include "../nam/pipeline/nam_pipeline_loader.h"

#if CP100FX_NAM_AUDIO_TEST
#if !defined(DEV_BOARD) || CP100FX_AUDIO_BLOCK_FRAMES != 32
#error Baked NAM audio test requires DEV_BOARD and 32 frames
#endif
/* Host regression supplies a synthetic fixture and a stub kernel. */
#ifndef NAM_AUDIO_FIXTURE_CRC
#include "../nam/pipeline/nam_audio_fixture.h"
#endif
#endif

extern const float dm *NAM_IN;
extern float dm *NAM_OUT;
extern unsigned long NAM_N[2];
extern void nam_reset_c(void);
extern void nam_process_c(void);

#pragma align _LONG
static float dm nam_out[32];
#pragma align _LONG
static float dm nam_zero[32];

volatile int cp100fx_nam_audio_status;
volatile unsigned int cp100fx_nam_audio_crc;
volatile unsigned int cp100fx_nam_audio_enable_request;
volatile unsigned int cp100fx_nam_audio_bypass; /* dry monitor, still runs */
volatile unsigned int cp100fx_nam_audio_input_channel;
volatile unsigned int cp100fx_nam_audio_state;
volatile unsigned int cp100fx_nam_audio_warm_remaining;
volatile unsigned int cp100fx_nam_audio_blocks;
volatile unsigned int cp100fx_nam_audio_mode1_before;
volatile unsigned int cp100fx_nam_audio_mode1_after;

/* ISR-owned except initialization while DMA stopped. Mix endpoints are
 * multiples of 1/4; intermediate sample steps are exactly 1/128. */
static unsigned int mix_steps;

static int nam_fault(int code)
{
    cp100fx_nam_audio_status = code;
    cp100fx_nam_audio_state = CP100FX_NAM_FAULT;
    cp100fx_nam_audio_warm_remaining = mix_steps = 0u;
    return 0;
}

static int nam_run(const float dm *input)
{
    unsigned int i;
    union { float value; uint32_t bits; } sample;
    unsigned int before = CP100FX_NAM_MODE1_READ();
    NAM_IN = input;
    NAM_OUT = nam_out;
    NAM_N[0] = 32u;
    nam_process_c();
    cp100fx_nam_audio_mode1_before = before;
    cp100fx_nam_audio_mode1_after = CP100FX_NAM_MODE1_READ();
    if (before != cp100fx_nam_audio_mode1_after) return nam_fault(-4);
    for (i = 0u; i < 32u; ++i) {
        sample.value = nam_out[i];
        if ((sample.bits & 0x7f800000u) == 0x7f800000u) return nam_fault(-3);
    }
    return 1;
}

static int nam_module_init(void)
{
    cp100fx_nam_audio_status = 0;
    cp100fx_nam_audio_crc = cp100fx_nam_audio_blocks = 0u;
    cp100fx_nam_audio_mode1_before = cp100fx_nam_audio_mode1_after = 0u;
    cp100fx_nam_audio_enable_request = cp100fx_nam_audio_bypass = 0u;
    cp100fx_nam_audio_input_channel = 0u;
    cp100fx_nam_audio_state = CP100FX_NAM_OFF;
    cp100fx_nam_audio_warm_remaining = mix_steps = 0u;
#if CP100FX_NAM_AUDIO_TEST
    {
        unsigned long dm *image = nam_pipeline_staging();
        unsigned int i;
        int result;
        cp100fx_nam_audio_status = 1;
        if (!image) { nam_fault(-1); return -1; }
        for (i = 0u; i < NAM_N2P1_WORDS; ++i) image[i] = nam_audio_image[i];
        cp100fx_nam_audio_crc = image[6];
        if (image[6] != NAM_AUDIO_FIXTURE_CRC) { nam_fault(-2); return -1; }
        result = nam_pipeline_load(image, NAM_N2P1_WORDS);
        if (result) { nam_fault(-10 - result); return -1; }
        return 1;
    }
#else
    /* The SD loader publishes the first model after audio starts. */
    return 0;
#endif
}

static int nam_module_reset(void)
{
    unsigned int i, block, before;
    if (cp100fx_nam_audio_status != 1 && cp100fx_nam_audio_status != 2) return 0;
    before = CP100FX_NAM_MODE1_READ();
    nam_reset_c();
    if (before != CP100FX_NAM_MODE1_READ()) return nam_fault(-4);
    for (i = 0u; i < 32u; ++i) nam_zero[i] = 0.0f;
    /* Only while DMA stopped. Preserve the proven startup zero prewarm. */
    for (block = 0u; block < CP100FX_NAM_WARM_BLOCKS; ++block)
        if (!nam_run(nam_zero)) return 0;
    cp100fx_nam_audio_status = 2;
    cp100fx_nam_audio_enable_request = 1u;
    cp100fx_nam_audio_state = CP100FX_NAM_ACTIVE;
    cp100fx_nam_audio_warm_remaining = 0u;
    mix_steps = CP100FX_NAM_FADE_BLOCKS;
    return 1;
}

static int nam_needs_process(void)
{
    return cp100fx_nam_audio_status == 2 &&
        (cp100fx_nam_audio_enable_request ||
         cp100fx_nam_audio_state != CP100FX_NAM_OFF);
}

static int nam_parameter(unsigned int parameter, unsigned int value)
{
    if (value > 1u) return 0;
    switch (parameter) {
    case CP100FX_DSP_PARAM_ENABLE:
        cp100fx_nam_audio_enable_request = value; return 1;
    case CP100FX_DSP_PARAM_MONITOR:
        cp100fx_nam_audio_bypass = value; return 1;
    case CP100FX_DSP_PARAM_INPUT:
        cp100fx_nam_audio_input_channel = value; return 1;
    default: return 0;
    }
}

static int nam_module_process(cp100fx_dsp_block_t *block)
{
    unsigned int i, enable, monitor, state, next_mix;
    const float dm *src;
    float alpha, delta;
    if (cp100fx_nam_audio_status != 2) return 0;
    if (block->frames != 32u) { nam_fault(-5); return -1; }

    /* Read requests once at block boundary, no foreground writes to history. */
    enable = cp100fx_nam_audio_enable_request != 0u;
    monitor = cp100fx_nam_audio_bypass != 0u;
    src = cp100fx_nam_audio_input_channel ? block->right : block->left;
    state = cp100fx_nam_audio_state;

    if (!enable && !mix_steps) {
        cp100fx_nam_audio_warm_remaining = 0u;
        cp100fx_nam_audio_state = CP100FX_NAM_OFF;
        return 0;
    }
    if (enable && state == CP100FX_NAM_OFF) {
        /* FIR/dilated feed-forward finite history: 7168 live samples replace
         * all stale history before wet returns. No runtime raw reset, no
         * foreground IRQ-masked calls and no second instance. */
        cp100fx_nam_audio_warm_remaining = CP100FX_NAM_WARM_BLOCKS;
        state = CP100FX_NAM_WARMING;
    }
    if (!nam_run(src)) return -1; /* block untouched on fault */
    ++cp100fx_nam_audio_blocks;

    if (state == CP100FX_NAM_WARMING) {
        if (--cp100fx_nam_audio_warm_remaining == 0u)
            cp100fx_nam_audio_state = CP100FX_NAM_FADING_IN;
        else
            cp100fx_nam_audio_state = CP100FX_NAM_WARMING;
        return 0; /* stereo dry while rebuilding history */
    }

    /* Full wet or legacy selected-channel dry monitor, one mono model.
     * Read target before overwriting either plane, including src alias. */
    if (enable && mix_steps == CP100FX_NAM_FADE_BLOCKS) {
        for (i = 0u; i < 32u; ++i) {
            float target = monitor ? src[i] : nam_out[i];
            block->left[i] = block->right[i] = target;
        }
        cp100fx_nam_audio_state = CP100FX_NAM_ACTIVE;
        return 1;
    }

    next_mix = enable ? mix_steps + 1u : mix_steps - 1u;
    alpha = (float)mix_steps * (1.0f / CP100FX_NAM_FADE_BLOCKS);
    delta = enable ? (1.0f / 128.0f) : (-1.0f / 128.0f);
    for (i = 0u; i < 32u; ++i) {
        float target = monitor ? src[i] : nam_out[i];
        float l = block->left[i], r = block->right[i];
        alpha += delta;
        block->left[i] = l + (target - l) * alpha;
        block->right[i] = r + (target - r) * alpha;
    }
    mix_steps = next_mix;
    cp100fx_nam_audio_state = enable ?
        (mix_steps == CP100FX_NAM_FADE_BLOCKS ? CP100FX_NAM_ACTIVE : CP100FX_NAM_FADING_IN) :
        (mix_steps ? CP100FX_NAM_FADING_OUT : CP100FX_NAM_OFF);
    return 1;
}

const cp100fx_dsp_module_t cp100fx_dsp_nam = {
    CP100FX_DSP_MODULE_NAM, nam_module_init, nam_module_reset,
    nam_needs_process, nam_module_process, nam_parameter
};
#else
#if CP100FX_NAM_AUDIO_TEST
#error Baked NAM audio and comparison profile are mutually exclusive
#endif
#endif

#if !CP100FX_NAM_PROFILE
/* Single core. Once disabled and OFF, no interrupt can start inference
 * before publication. A fault also leaves the kernel idle with zero mix. */
int nam_acquire_model(void)
{
    if (cp100fx_dsp_preset_busy()) return 0;
    if (cp100fx_nam_audio_enable_request) return 0;
    if (cp100fx_nam_audio_state != CP100FX_NAM_OFF &&
        cp100fx_nam_audio_state != CP100FX_NAM_FAULT) return 0;
    cp100fx_nam_audio_status = 1;
    return 1;
}

void nam_publish_model(int valid, unsigned int crc)
{
    if (!valid) { nam_fault(-6); return; }
    cp100fx_nam_audio_crc = crc;
    cp100fx_nam_audio_blocks = 0;
    cp100fx_nam_audio_bypass = 0;
    cp100fx_nam_audio_state = CP100FX_NAM_OFF;
    cp100fx_nam_audio_enable_request = 1;
    /* Publish last. The next normal audio block starts live warmup. */
    cp100fx_nam_audio_status = 2;
}
#endif
