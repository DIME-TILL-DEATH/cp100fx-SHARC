/* Actual module/chain C with a deterministic fake ASM backend.
 * This is a state/ownership/audio-routing regression, not NAM parity/timing. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#ifndef CP100FX_NAM_AUDIO_TEST
#define CP100FX_NAM_AUDIO_TEST 1
#endif
#define dm
static unsigned int test_mode1 = 0x01011800u;
#define CP100FX_NAM_MODE1_READ() (test_mode1)
#define NAM_AUDIO_FIXTURE_CRC 0x12345678ul
#if CP100FX_NAM_AUDIO_TEST
static const unsigned long nam_audio_image[12639] = { [6] = NAM_AUDIO_FIXTURE_CRC };
#endif
#include "../../source/modules/nam/nam.c"
#include "../../source/dsp/dsp_chain.c"
#include "../../source/audio/audio.h"

static unsigned long staging[12639];
static unsigned int loads, resets, calls, fail;
const float *NAM_IN;
float *NAM_OUT;
unsigned long NAM_N[2];

unsigned long *nam_pipeline_staging(void) { return staging; }
int nam_pipeline_load(const unsigned long *image, unsigned long words)
{
    assert(image == staging && words == 12639ul && image[6] == NAM_AUDIO_FIXTURE_CRC);
    ++loads;
    return 0;
}
void nam_reset_c(void) { ++resets; }
void nam_process_c(void)
{
    unsigned int i;
    assert(NAM_N[0] == 32u);
    ++calls;
    if (fail == 2u) test_mode1 ^= 1u;
    for (i = 0u; i < 32u; ++i)
        NAM_OUT[i] = fail == 1u ? NAN : NAM_IN[i] * 2.0f;
}

static int in_l[32], in_r[32], out_l[32], out_r[32], expected_l[32], expected_r[32];

static void process(void)
{
    cp100fx_dsp_chain_process(in_l, in_r, out_l, out_r, 32u);
}

static void dry(void)
{
    cp100fx_process_block(in_l, in_l, expected_l, expected_r, 32u);
    assert(!memcmp(out_l, expected_l, sizeof(out_l)));
    assert(!memcmp(out_r, expected_r, sizeof(out_r)));
}

int main(void)
{
    unsigned int i;
    cp100fx_audio_init();
    cp100fx_set_master_volume(127u);
    for (i = 0u; i < 32u; ++i) { in_l[i] = 1048576; in_r[i] = -2097152; }
    cp100fx_dsp_chain_init();
    assert(!cp100fx_dsp_set_parameter(999u, CP100FX_DSP_PARAM_ENABLE, 1u));
    assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, 99u, 1u));
    assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, CP100FX_DSP_PARAM_ENABLE, 2u));
#if CP100FX_NAM_AUDIO_TEST
    assert(loads == 1u && resets == 1u && calls == 224u);
    assert(nam_ctx.status == 2 && nam_ctx.state == CP100FX_NAM_ACTIVE);
    process();
    assert(out_l[0] == 2097152 && out_r[31] == 2097152);
    assert(nam_ctx.blocks == 1u);
    /* Requests have no effect before the callback. */
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, CP100FX_DSP_PARAM_ENABLE, 0u));
    assert(nam_ctx.state == CP100FX_NAM_ACTIVE);
    process();
    assert(nam_ctx.state == CP100FX_NAM_FADING_OUT);
    assert(out_r[0] > out_r[31]);
    /* Reverse mid-fade; still contiguous history, no new warmup. */
    nam_ctx.enable_request = 1u;
    process();
    assert(nam_ctx.state == CP100FX_NAM_ACTIVE && out_l[31] == 2097152);
    nam_ctx.enable_request = 0u;
    for (i = 0u; i < 4u; ++i) process();
    assert(nam_ctx.state == CP100FX_NAM_OFF);
    assert(out_l[31] == in_l[31] && out_r[31] == in_l[31]);
    {
        unsigned int n = calls;
        process(); dry();
        assert(calls == n);
        nam_ctx.enable_request = 1u;
        process(); dry();
        assert(nam_ctx.warm_remaining == 223u);
        nam_ctx.enable_request = 0u;
        process(); dry();
        assert(calls == n+1u && nam_ctx.state == CP100FX_NAM_OFF);
        nam_ctx.enable_request = 1u;
        for (i = 0u; i < 224u; ++i) { process(); dry(); }
        assert(nam_ctx.state == CP100FX_NAM_FADING_IN);
        assert(nam_ctx.warm_remaining == 0u && calls == n+225u);
        for (i = 0u; i < 4u; ++i) process();
        assert(nam_ctx.state == CP100FX_NAM_ACTIVE);
        assert(out_l[31] == 2097152 && out_r[31] == 2097152);
    }
    nam_ctx.bypass = 1u;
    assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, CP100FX_DSP_PARAM_INPUT, 1u));
    process();
    assert(out_l[0] == in_l[0] && out_r[0] == in_l[0]);
    nam_ctx.bypass = 0u;
    for (i = 0u; i < 32u; ++i) in_l[i] = 6291456;
    process();
    assert(out_l[0] == CP100FX_SAMPLE_MAX && cp100fx_dsp_output_clips == 64u);
    /* Invalid kernel output never reaches the chain. Fault is latched. */
    fail = 1u;
    process(); dry();
    assert(nam_ctx.status == -3 && nam_ctx.state == CP100FX_NAM_FAULT);
    {
        unsigned int n = calls;
        nam_ctx.enable_request = 1u;
        process(); dry();
        assert(calls == n);
    }
    assert(loads == 1u && resets == 1u);
    /* Restart only in this stopped-DMA host context. MODE1 fault latches too. */
    fail = 0u;
    cp100fx_dsp_chain_init();
    assert(nam_ctx.status == 2);
    fail = 2u;
    process(); dry();
    assert(nam_ctx.status == -4 && nam_ctx.state == CP100FX_NAM_FAULT);
    assert(loads == 2u && resets == 2u);
#else
    assert(!loads && !resets && !calls && nam_ctx.status == 0);
    cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, CP100FX_DSP_PARAM_ENABLE, 1u);
    process(); dry();
    assert(!calls && nam_ctx.state == CP100FX_NAM_OFF);
#endif
    /* A real chain test: with the fake NAM doubling a subthreshold input,
     * the detector must remain closed even though NAM output exceeds it. */
    fail = 0u;
    cp100fx_dsp_chain_init();
    for (i = 0; i < 32; ++i) { in_l[i] = 838861; in_r[i] = 8388607; }
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_GATE, CP100FX_DSP_PARAM_THRESHOLD, 127));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_GATE, CP100FX_DSP_PARAM_ENABLE, 1));
    for (i = 0; i < 4; ++i) process();
    assert(out_l[31] == 0 && out_r[31] == 0);
    for (i = 0; i < 32; ++i) in_l[i] = 4194304;
    for (i = 0; i < 4; ++i) process();
    assert(out_l[31] > 0);
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_GATE, CP100FX_DSP_PARAM_ENABLE, 0));
    for (i = 0; i < 4; ++i) process();
    assert(!cp100fx_gate.needs_process(&gate_ctx));
#if CP100FX_NAM_AUDIO_TEST
    assert(out_l[31] == CP100FX_SAMPLE_MAX && out_r[31] == CP100FX_SAMPLE_MAX);
#else
    dry();
#endif
    assert(cp100fx_dsp_output_invalid == 0u);
    return 0;
}
