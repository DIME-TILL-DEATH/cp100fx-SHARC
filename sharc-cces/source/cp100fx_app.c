#include "audio/audio.h"
#include "dsp/dsp_chain.h"
#include "config.h"
#include "modules/nam/pipeline/nam_pipeline_loader.h"
#include "board/platform.h"
#include "control/transport.h"
#include "audio/meters.h"
#include "control/wire.h"

static const struct {
    enum WirePresetMode mode;
    void (*process)(const int *, const int *, int *, int *, unsigned int);
} a2full_profile = { WIRE_A2FULL, cp100fx_dsp_chain_process };
/* Only A2-Full is implemented; no runtime switch until another profile exists. */
#include "modules/nam/pipeline/nam_profile_mode.h"
#include "memory/memory_guard.h"
#include "memory/sdram_pool.h"
#if CP100FX_DSP_BENCH
#if !defined(DEV_BOARD) || CP100FX_NAM_PROFILE || CP100FX_NAM_AUDIO_TEST || !CP100FX_SDRAM_FULL_TEST
#error DSP Bench requires normal DEV_BOARD with qualified full SDRAM, not NAM test profiles
#endif
#include "bench/dsp_bench.h"
#endif
#if CP100FX_NAM_TRAINED && !CP100FX_SDRAM_TEST
#error Trained profile requires the SDRAM configuration
#endif
#if CP100FX_NAM_PROFILE
#if !defined(DEV_BOARD) || CP100FX_AUDIO_BLOCK_FRAMES != 32
#error NAM profiling requires DEV_BOARD and 32 frames
#endif
#include "modules/nam/pipeline/nam_profile.h"
#endif

int main(void)
{
	cp100fx_audio_init();

	if (cp100fx_platform_init_safe() != 0)
		return 1;

	nam_pipeline_memory_init();
	cp100fx_sdram_pool_init(); /* Only the fully qualified cold span. */
#if CP100FX_DSP_BENCH
    cp100fx_dsp_bench_run();
    for (;;) { /* Standalone benchmark: READY inactive, no audio/SPI DMA. */ }
#elif CP100FX_NAM_PROFILE
	nam_profile_run();
	for (;;) { /* Keep READY inactive and results available to CCES. */ }
#else
    cp100fx_dsp_chain_init(); /* Module load/reset/prewarm, before DMA. */
    if (cp100fx_platform_start_audio_dma() != 0)
        return 4;
    /* STM32 holds the codec in reset. Arm SPI before READY falls. */
    while (cp100fx_stats.audio_blocks < 64u)
        ;
    control_start();
    for (;;)
        control_poll();
#endif
}

/*
 * Called by the board SPORT/DMA half-buffer callback after unpacking the
 * codec's 24-bit samples into right-aligned signed arrays.
 */
void cp100fx_audio_dma_callback(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frames)
{
	a2full_profile.process(rx_left, rx_right, tx_left, tx_right, frames);
    meters_process(rx_left, rx_right, tx_left, tx_right, frames);
}
