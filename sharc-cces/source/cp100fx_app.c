#include "audio/audio.h"
#include "dsp/dsp_chain.h"
#include "config.h"
#include "nam/pipeline/nam_pipeline_loader.h"
#include "board/platform.h"
#include "board/sru_data_routes.h"
#include "control/transport.h"
#include "audio/meters.h"
#include "nam/pipeline/nam_profile_mode.h"
#include "memory/memory_guard.h"
#if CP100FX_NAM_TRAINED && !CP100FX_SDRAM_BRINGUP
#error Trained profile requires the standalone SDRAM configuration
#endif
#if CP100FX_NAM_PROFILE
#if !defined(DEV_BOARD) || !CP100FX_STANDALONE_BRINGUP || CP100FX_AUDIO_BLOCK_FRAMES != 32
#error NAM profiling requires standalone DEV_BOARD and 32 frames
#endif
#include "nam/pipeline/nam_profile.h"
#endif

int main(void)
{
	cp100fx_audio_init();

	if (cp100fx_platform_init_safe() != 0)
		return 1;

	nam_pipeline_memory_init();
#if !CP100FX_NAM_PROFILE
	cp100fx_dsp_chain_init(); /* Module load/reset/prewarm, before DMA. */
#endif

#if CP100FX_NAM_PROFILE
	nam_profile_run();
	for (;;) { /* Keep READY inactive and results available to CCES. */ }
#else
    if (cp100fx_platform_start_audio_dma() != 0)
        return 4;
#if CP100FX_STANDALONE_BRINGUP
    cp100fx_set_master_volume(CP100FX_BRINGUP_MASTER_VOLUME);
#endif
#if defined(DEV_BOARD)
    while (cp100fx_stats.audio_blocks < 64u)
        ;
#if DSP_SPI_CONTROL
    control_start(); /* Arms the header before releasing codec startup. */
#else
    board_ready_high(0);
#endif
#endif
    for (;;) {
#if DSP_SPI_CONTROL
        control_poll();
#endif
    }
#endif
}

/*
 * Called by the board SPORT/DMA half-buffer callback after unpacking the
 * codec's 24-bit samples into right-aligned signed arrays.
 */
void cp100fx_audio_dma_callback(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frames)
{
	cp100fx_dsp_chain_process(rx_left, rx_right, tx_left, tx_right, frames);
#if DSP_SPI_CONTROL
    meters_process(rx_left, rx_right, tx_left, tx_right, frames);
#endif
}
