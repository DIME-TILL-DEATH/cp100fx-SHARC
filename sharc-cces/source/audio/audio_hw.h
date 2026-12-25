#ifndef CP100FX_AUDIO_HW_H
#define CP100FX_AUDIO_HW_H

/*
 * AK4621 audio path: DAI clocks from the PCG, SPORT3 RX / SPORT0 TX in I2S
 * slave mode, chained ping-pong DMA, block processing in the SPORT3
 * interrupt through cp100fx_audio_dma_callback().
 */

/*
 * Route and start MCLK/BICK/LRCK from the PCG. Called early: the STM32 powers
 * up the codec while the SHARC is still receiving the startup presets, and
 * the codec needs its clocks then. No SPORT is running yet.
 */
void cp100fx_audio_hw_start_clocks(void);

/* Configure SPORT3/SPORT0 and the DMA chains, install the ISR, and go. */
int cp100fx_audio_hw_start_dma(void);

#endif
