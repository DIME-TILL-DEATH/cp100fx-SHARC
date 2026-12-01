#ifndef CP100FX_PLATFORM_H
#define CP100FX_PLATFORM_H

/*
 * ADSP-21489 / CCES bindings for the CP100FX board. The implementation is in
 * cp100fx_platform.c on top of cp100fx_spi_slave.c and cp100fx_audio_hw.c;
 * SPI values are kept in 32-bit words masked to 16 bits.
 */

/* Counters for the debugger (Expressions / Memory view); never reset at run time. */
typedef struct
{
	volatile unsigned int spi_pairs;     /* pairs received */
	volatile unsigned int spi_timeouts;  /* pairs that stalled with SSEL active */
	volatile unsigned int audio_blocks;  /* audio DMA blocks processed */
} cp100fx_stats_t;

extern cp100fx_stats_t cp100fx_stats;

/*
 * Safe startup: ready line idle high, SPIA slave on DPI_P01..P04, codec data
 * routes, and the audio clocks (MCLK/BICK/LRCK) running. No audio DMA yet.
 */
int cp100fx_platform_init_safe(void);
/*
 * Arm SPI reception of two 16-bit words (TX words are zero), then pulse the
 * DAI_P07 / STM32 PB9 ready line, then block until the pair has arrived. Both
 * words are masked to 16 bits. Waits indefinitely while SSEL is inactive;
 * returns -1 if a transfer stalls with SSEL active.
 */
int cp100fx_platform_ready_receive_spi_pair(unsigned int *word0,
		unsigned int *word1);
/* Read the confirmed runtime SPI slave-select state without driving it. */
int cp100fx_platform_spi_select_active(void);
/* 1 if SSEL stays active for a settle time (bulk transfer), 0 if released. */
int cp100fx_platform_spi_select_held(void);
/* Returns 0 when SSEL went inactive, -1 if it stayed active too long. */
int cp100fx_platform_wait_spi_select_inactive(void);
/* Start SPORT/DMA; the output stays muted until the master volume is raised. */
int cp100fx_platform_start_audio_dma(void);

/*
 * Called from the SPORT3 interrupt for every finished block, with the
 * codec's 24-bit samples already unpacked into right-aligned signed arrays.
 * Implemented in cp100fx_app.c.
 */
void cp100fx_audio_dma_callback(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frames);

#endif
