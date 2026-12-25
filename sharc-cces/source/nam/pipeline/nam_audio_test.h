#ifndef NAM_AUDIO_TEST_H
#define NAM_AUDIO_TEST_H
/* Single TU in cp100fx_app.c; never used in comparative profile.
 * One mono Full model, left ADC -> dual-mono DAC, no cabinet module. */
#include <stdint.h>
#include <sysreg.h>
#include "../../cp100fx_audio.h"
#include "nam_pipeline_loader.h"
#include "nam_audio_fixture.h"
extern const float dm *NAM_IN;
extern float dm *NAM_OUT;
extern unsigned long NAM_N[2];
extern void nam_reset_c(void);
extern void nam_process_c(void);

#pragma align _LONG
static float dm nam_audio_in[32];
#pragma align _LONG
static float dm nam_audio_out[32];

/* 0 off, 1 loading, 2 ready, -1 no staging, -2 fixture CRC,
 * -3 invalid output, -4 MODE1 mismatch, -5 frame count, -10-loader result. */
volatile int cp100fx_nam_audio_status;
volatile unsigned int cp100fx_nam_audio_crc;
volatile unsigned int cp100fx_nam_audio_bypass; /* dry monitor; still computes NAM */
volatile unsigned int cp100fx_nam_audio_input_channel; /* 0 left, nonzero right */
volatile unsigned int cp100fx_nam_audio_blocks, cp100fx_nam_audio_clips;
volatile unsigned int cp100fx_nam_audio_mode1_before, cp100fx_nam_audio_mode1_after;

static int nam_audio_run(void)
{
    unsigned int i;
    union { float value; uint32_t bits; } sample;
    unsigned int before = (unsigned int)sysreg_read(sysreg_MODE1);
    NAM_IN = nam_audio_in;
    NAM_OUT = nam_audio_out;
    NAM_N[0] = 32u;
    nam_process_c();
    cp100fx_nam_audio_mode1_before = before;
    cp100fx_nam_audio_mode1_after = (unsigned int)sysreg_read(sysreg_MODE1);
    if (before != cp100fx_nam_audio_mode1_after) {
        cp100fx_nam_audio_status = -4;
        return 0;
    }
    for (i = 0; i < 32u; ++i) {
        sample.value = nam_audio_out[i];
        if ((sample.bits & 0x7f800000u) == 0x7f800000u) {
            cp100fx_nam_audio_status = -3;
            return 0;
        }
    }
    return 1;
}

static void nam_audio_init(void)
{
    unsigned long dm *image = nam_pipeline_staging();
    unsigned int i, block, before;
    int result;
    cp100fx_nam_audio_status = 1;
    if (!image) { cp100fx_nam_audio_status = -1; return; }
    for (i = 0; i < NAM_N2P1_WORDS; ++i) image[i] = nam_audio_image[i];
    cp100fx_nam_audio_crc = image[6];
    if (image[6] != NAM_AUDIO_FIXTURE_CRC) {
        cp100fx_nam_audio_status = -2; return;
    }
    result = nam_pipeline_load(image, NAM_N2P1_WORDS);
    if (result) { cp100fx_nam_audio_status = -10 - result; return; }
    before = (unsigned int)sysreg_read(sysreg_MODE1);
    nam_reset_c();
    if (before != (unsigned int)sysreg_read(sysreg_MODE1)) {
        cp100fx_nam_audio_status = -4; return;
    }
    /* 7168 zero samples exceeds A2-Full receptive field (6347).
     * Prewarm before enabling DMA/READY; not inside an ISR. */
    for (i = 0; i < 32u; ++i) nam_audio_in[i] = 0.0f;
    for (block = 0; block < 224u; ++block)
        if (!nam_audio_run()) return;
    cp100fx_nam_audio_status = 2;
}

static int nam_audio_q23(float sample)
{
    if (sample >= 8388607.0f) {
        if (sample > 8388607.0f) ++cp100fx_nam_audio_clips;
        return CP100FX_SAMPLE_MAX;
    }
    if (sample <= -8388608.0f) {
        if (sample < -8388608.0f) ++cp100fx_nam_audio_clips;
        return CP100FX_SAMPLE_MIN;
    }
    return (int)sample;
}

/* Return 1 when output filled. Faults fall back to existing gain-only path.
 * Only caller after startup is SPORT3 ISR. Bypass keeps model history running. */
static int nam_audio_process(const int *rx_left, const int *rx_right,
        int *tx_left, int *tx_right, unsigned int frames)
{
    unsigned int i, bypass;
    const int *src;
    float gain;
    if (cp100fx_nam_audio_status != 2) return 0;
    if (frames != 32u) { cp100fx_nam_audio_status = -5; return 0; }
    bypass = cp100fx_nam_audio_bypass;
    src = cp100fx_nam_audio_input_channel ? rx_right : rx_left;
    for (i = 0; i < 32u; ++i)
        nam_audio_in[i] = (float)src[i] * (1.0f / 8388608.0f);
    if (!nam_audio_run()) return 0;
    ++cp100fx_nam_audio_blocks;
    if (bypass) {
        cp100fx_process_block(src, src, tx_left, tx_right, frames);
        return 1;
    }
    gain = (float)cp100fx_get_effective_volume() * (8388608.0f / 127.0f);
    for (i = 0; i < 32u; ++i) {
        int sample = nam_audio_q23(nam_audio_out[i] * gain);
        tx_left[i] = tx_right[i] = sample;
    }
    return 1;
}
#endif
