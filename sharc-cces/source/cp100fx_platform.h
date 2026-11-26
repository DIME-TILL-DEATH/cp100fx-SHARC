#ifndef CP100FX_PLATFORM_H
#define CP100FX_PLATFORM_H

/*
 * Board-specific ADSP-21489/CCES bindings that still require implementation.
 * The implementation must use the exact CCES support-package APIs/register
 * definitions and keep SPI values in 32-bit words masked to 16 bits.
 */
int cp100fx_platform_init_safe(void);
/*
 * Preload two zero TX words and arm reception for two SPI words before
 * generating the PB9/DAI_P07 high-to-low ready edge, then block until the
 * pair has arrived. Mask both words to 16 bits. The STM32 starts clocking
 * immediately after that edge; its current driver ignores MISO.
 */
int cp100fx_platform_ready_receive_spi_pair(unsigned int *word0,
		unsigned int *word1);
/* Read the confirmed runtime SPI slave-select state without driving it. */
int cp100fx_platform_spi_select_active(void);
int cp100fx_platform_wait_spi_select_inactive(void);
/* Start SPORT/DMA only after route, clock and sample-format checks pass. */
int cp100fx_platform_start_audio_dma(void);

#endif
