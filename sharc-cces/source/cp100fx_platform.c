#include <Cdef21489.h>
#include <def21489.h>

#include "cp100fx_audio_hw.h"
#include "cp100fx_config.h"
#include "cp100fx_platform.h"
#include "cp100fx_spi_slave.h"
#include "cp100fx_sru_data_routes.h"
#include "cp100fx_sru_spi_routes.h"

cp100fx_stats_t cp100fx_stats;

int cp100fx_platform_init_safe(void)
{
	/* Ready line first: idle high before the STM32 can wait on it. */
	cp100fx_configure_ready_output();

	cp100fx_configure_runtime_spi_routes();
	cp100fx_spi_slave_init();

	cp100fx_configure_codec_data_routes();
	cp100fx_audio_hw_start_clocks();
	return 0;
}

int cp100fx_platform_ready_receive_spi_pair(unsigned int *word0,
		unsigned int *word1)
{
	unsigned int stalled = 0u;
	int selected = 0;

	/* Arm first: the STM32 clocks the pair right after the ready edge. */
	cp100fx_spi_slave_arm_pair();
	cp100fx_ready_falling_edge();

	for (;;)
	{
		if (cp100fx_spi_slave_pair_ready(word0, word1))
		{
			++cp100fx_stats.spi_pairs;
			return 0;
		}

		if (cp100fx_spi_slave_select_active())
		{
			selected = 1;
			if (++stalled > CP100FX_SPI_PAIR_TIMEOUT_POLLS)
			{
				++cp100fx_stats.spi_timeouts;
				return -1;
			}
		}
		else if (selected)
		{
			/* SSEL released before both words arrived: aborted transfer. */
			++cp100fx_stats.spi_timeouts;
			return -1;
		}
		else
		{
			stalled = 0u;
		}
	}
}

int cp100fx_platform_spi_select_active(void)
{
	return cp100fx_spi_slave_select_active();
}

/*
 * A bulk transfer keeps SSEL low while the STM32 waits for the next ready
 * pulse; a single parameter releases it right after the second word.
 */
int cp100fx_platform_spi_select_held(void)
{
	unsigned int polls;

	for (polls = 0u; polls < CP100FX_SSEL_SETTLE_POLLS; ++polls)
	{
		if (!cp100fx_spi_slave_select_active())
			return 0;
	}
	return 1;
}

int cp100fx_platform_wait_spi_select_inactive(void)
{
	unsigned int polls;

	for (polls = 0u; polls < CP100FX_SPI_PAIR_TIMEOUT_POLLS; ++polls)
	{
		if (!cp100fx_spi_slave_select_active())
			return 0;
	}
	++cp100fx_stats.spi_timeouts;
	return -1;
}

int cp100fx_platform_start_audio_dma(void)
{
	return cp100fx_audio_hw_start_dma();
}
