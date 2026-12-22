#include "cp100fx_audio.h"
#include "cp100fx_config.h"
#include "cp100fx_memory_guard.h"
#include "cp100fx_platform.h"
#include "cp100fx_protocol.h"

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

#if CP100FX_STANDALONE_BRINGUP
	/*
	 * Bench bring-up without the STM32 preset stream: clocks, SPORT and DMA
	 * start immediately and the codec path runs as a volume-scaled
	 * pass-through. A runtime parameter write from the STM32 still works.
	 */
	if (cp100fx_platform_start_audio_dma() != 0)
		return 4;
	cp100fx_set_master_volume(CP100FX_BRINGUP_MASTER_VOLUME);
	/* SPI is not polled here, so a missing STM32 cannot mute the output. */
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
	cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, frames);
}
