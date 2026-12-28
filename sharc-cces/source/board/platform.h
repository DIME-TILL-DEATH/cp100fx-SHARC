#ifndef CP100FX_PLATFORM_H
#define CP100FX_PLATFORM_H

typedef struct {
    volatile unsigned int audio_blocks;
} cp100fx_stats_t;

extern cp100fx_stats_t cp100fx_stats;
int cp100fx_platform_init_safe(void);
int cp100fx_platform_start_audio_dma(void);

/*
 * Called from the SPORT3 interrupt for every finished block, with the
 * codec's 24-bit samples already unpacked into right-aligned signed arrays.
 * Implemented in cp100fx_app.c.
 */
void cp100fx_audio_dma_callback(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frames);

#endif
