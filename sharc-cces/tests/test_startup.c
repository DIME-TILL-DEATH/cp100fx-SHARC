/* Run the application entry against synchronous board/DMA doubles. */
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#define main dsp_main
#define dm
#include "../source/cp100fx_app.c"
#undef main

static jmp_buf polling;
static unsigned stage;
static int dma_failure;
cp100fx_stats_t cp100fx_stats;

int cp100fx_platform_init_safe(void)
{
    assert(stage == 0 && cp100fx_get_master_volume() == 127);
    stage = 1;
    return 0;
}
void nam_pipeline_memory_init(void) { assert(stage == 1); stage = 2; }
void cp100fx_sdram_pool_init(void) { assert(stage == 2); stage = 3; }
void cp100fx_dsp_chain_init(void) { assert(stage == 3); stage = 4; }
void cp100fx_dsp_chain_process(const int *l, const int *r, int *a, int *b, unsigned n)
{
    cp100fx_process_block(l, r, a, b, n);
}
int cp100fx_platform_start_audio_dma(void)
{
    int input = 123456, l, r;
    assert(stage == 4);
    if (dma_failure) return -1;
    for (unsigned i = 0; i < 64; ++i) {
        cp100fx_audio_dma_callback(&input, &input, &l, &r, 1);
        assert(l == input && r == input);
        ++cp100fx_stats.audio_blocks;
    }
    stage = 5;
    return 0;
}
void control_start(void)
{
    meter_sample_t sample;
    assert(stage == 5 && cp100fx_stats.audio_blocks == 64);
    assert(cp100fx_get_master_volume() == 127);
    assert(meters_snapshot(METER_INPUT, &sample) && sample.left == 123456);
    assert(meters_snapshot(METER_OUTPUT, &sample) && sample.left == 123456);
    stage = 6;
}
void control_poll(void) { assert(stage == 6); longjmp(polling, 1); }

int main(void)
{
    dma_failure = 1;
    assert(dsp_main() == 4 && stage == 4);
    stage = 0;
    dma_failure = 0;
    cp100fx_set_volumes(99, 123);
    if (!setjmp(polling)) {
        dsp_main();
        assert(0);
    }
    puts("Unity-gain DSP startup, DMA failure and metering PASS");
    return 0;
}
