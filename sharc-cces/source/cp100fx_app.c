#include "cp100fx_audio.h"
#include "cp100fx_config.h"
#include "nam/pipeline/nam_pipeline_loader.h"
#include "cp100fx_platform.h"
#include "cp100fx_protocol.h"
#if defined(DEV_BOARD) && CP100FX_STANDALONE_BRINGUP
#include "cp100fx_sru_data_routes.h"
#endif

#include "nam/pipeline/nam_profile_mode.h"
#include "cp100fx_memory_guard.h"
#if CP100FX_NAM_AUDIO_TEST
#if CP100FX_NAM_PROFILE || !defined(DEV_BOARD) || !CP100FX_STANDALONE_BRINGUP || CP100FX_AUDIO_BLOCK_FRAMES != 32
#error Baked NAM audio test requires standalone DEV_BOARD, 32 frames and folded-only build
#endif
#include "nam/pipeline/nam_audio_test.h"
#endif
#if CP100FX_NAM_TRAINED && !CP100FX_SDRAM_BRINGUP
#error Trained profile requires the standalone SDRAM configuration
#endif
#if CP100FX_NAM_PROFILE
#if !defined(DEV_BOARD) || !CP100FX_STANDALONE_BRINGUP || CP100FX_AUDIO_BLOCK_FRAMES != 32
#error NAM profiling requires standalone DEV_BOARD and 32 frames
#endif
#include "nam/pipeline/nam_profile.h"
#endif

static int receive_pair(unsigned int *word0, unsigned int *word1)
{
	return cp100fx_platform_ready_receive_spi_pair(word0, word1);
}

static int receive_startup_presets(void)
{
	unsigned int word0;
	unsigned int word1;
	int result;

	cp100fx_startup_begin();
	for (;;)
	{
		if (receive_pair(&word0, &word1) != 0)
			return -1;

		result = cp100fx_startup_accept_pair(word0, word1);
		if (result == CP100FX_STARTUP_COMPLETE)
			return 0;
		/* Warnings do not stop the ready handshake; keep draining the stream. */
	}
}

static int service_runtime_transaction(void)
{
	unsigned int word0;
	unsigned int word1;
	int result;

	cp100fx_runtime_begin();
	if (receive_pair(&word0, &word1) != 0)
		return -1;
	result = cp100fx_runtime_accept_pair(word0, word1);

	if (result == CP100FX_RUNTIME_BULK_CANDIDATE &&
			cp100fx_platform_spi_select_held())
	{
		while (cp100fx_runtime_is_bulk_active())
		{
			if (receive_pair(&word0, &word1) != 0)
				return -1;
			result = cp100fx_runtime_accept_pair(word0, word1);
			if (result == CP100FX_RUNTIME_ERROR)
				return -1;
		}
	}

	if (cp100fx_platform_wait_spi_select_inactive() != 0)
		return -1;
	return cp100fx_runtime_end() == CP100FX_RUNTIME_END_OK ? 0 : -1;
}

int main(void)
{
	cp100fx_audio_init();

	if (cp100fx_platform_init_safe() != 0)
		return 1;

	nam_pipeline_memory_init();

#if CP100FX_NAM_PROFILE
	nam_profile_run();
	for (;;) { /* Keep READY inactive and results available to CCES. */ }
#elif CP100FX_STANDALONE_BRINGUP
#if CP100FX_NAM_AUDIO_TEST
	nam_audio_init(); /* Before DMA, while READY high and volume muted. */
#endif
	/*
	 * PCG clocks are running. Start SPORT and DMA after memory setup.
	 * Standalone path uses the baked mono NAM when enabled and ready;
	 * otherwise the existing volume-scaled pass-through. No STM32
	 * presets or runtime commands.
	 */
	if (cp100fx_platform_start_audio_dma() != 0)
		return 4;
	cp100fx_set_master_volume(CP100FX_BRINGUP_MASTER_VOLUME);
#if defined(DEV_BOARD)
	/* PCG drives both SPORTs even while AK4621 is held in reset.
	 * Keep READY inactive for 64 completed blocks (~42 ms) so the MCU
	 * can observe a CCES reload even without a board power cycle. */
	while (cp100fx_stats.audio_blocks < 64u)
		;
	cp100fx_assert_audio_ready();
#endif
	/* No runtime SPI polling in standalone mode. */
	for (;;)
	{
	}
#else
	if (receive_startup_presets() != 0)
		return 2;
	if (cp100fx_platform_wait_spi_select_inactive() != 0)
		return 3;
	if (cp100fx_platform_start_audio_dma() != 0)
		return 4;

	for (;;)
	{
		if (service_runtime_transaction() != 0)
		{
			/* Keep the device muted on a malformed or aborted transfer. */
			cp100fx_set_master_volume(0u);
		}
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
#if CP100FX_NAM_AUDIO_TEST
	if (nam_audio_process(rx_left, rx_right, tx_left, tx_right, frames)) return;
#endif
	cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, frames);
}
