#ifndef CP100FX_SPI_SLAVE_H
#define CP100FX_SPI_SLAVE_H

/*
 * Runtime SPIA slave (STM32 SPI2 master): 16-bit words, MSB first, mode 3,
 * pair reception through the SPI DMA so that the second word of a pair is
 * never lost while the core is busy in the audio interrupt.
 */

/* Reset SPIA and enable it as a slave; the SRU routes must already be set. */
void cp100fx_spi_slave_init(void);

/* Flush SPIA and arm the DMA for exactly two 16-bit words. */
void cp100fx_spi_slave_arm_pair(void);

/* Returns 1 and the two masked words once both words have been received. */
int cp100fx_spi_slave_pair_ready(unsigned int *word0, unsigned int *word1);

/* Read the DPI_P01 (SSEL) pin level: 1 when the STM32 asserts it (low). */
int cp100fx_spi_slave_select_active(void);

#endif
