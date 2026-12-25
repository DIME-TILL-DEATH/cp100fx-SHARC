#include <Cdef21489.h>
#include <def21489.h>

#include "cp100fx_spi_slave.h"

#define SPI_WORD_MASK 0x0000ffffu
/* Cannot be produced by a 16-bit word received with SGN=0 (zero extension). */
#define SPI_RX_EMPTY 0xffffffffu

/*
 * Slave, DMA transfers (TIMOD2), 16-bit, MSB first. STM32 SPI2 runs with
 * CPOL=High/CPHA=2nd edge, which is CLKPL=1 and CPHASE=1 here. SENDZ makes
 * MISO shift zeros because the STM32 never reads it. ISSEN enables the
 * SSEL input routed from DPI_P01.
 */
#define SPI_SLAVE_CTL \
	(SPIEN | ISSEN | TIMOD2 | SENDZ | WL16 | MSBF | CPHASE | CLKPL)

/* DMA target; stays in internal memory alongside the SPORT buffers. */
#pragma section("cp_dma", ZERO_INIT)
static volatile unsigned int rx_pair[2];

void cp100fx_spi_slave_init(void)
{
	/*
	 * The SPI master boot ROM leaves SPIA enabled as a master with its DMA
	 * running; stop everything before reconfiguring as a slave.
	 */
	*pSPIDMAC = 0u;
	*pSPICTL = 0u;
	*pSPIFLG = 0u;
	*pSPIBAUD = 0u;
	*pSPICTL = TXFLSH | RXFLSH;
	*pSPIDMAC = FIFOFLSH;
	*pSPIDMAC = 0u;
	*pSPICTL = SPI_SLAVE_CTL;
}

void cp100fx_spi_slave_arm_pair(void)
{
	*pSPIDMAC = 0u;
	*pSPICTL = SPI_SLAVE_CTL | TXFLSH | RXFLSH;
	*pSPIDMAC = FIFOFLSH;
	*pSPIDMAC = 0u;
	*pSPICTL = SPI_SLAVE_CTL;

	rx_pair[0] = SPI_RX_EMPTY;
	rx_pair[1] = SPI_RX_EMPTY;

	*pIISPI = (unsigned int)rx_pair;
	*pIMSPI = 1u;
	*pCSPI = 2u;
	*pSPIDMAC = SPIDEN | SPIRCV;
}

int cp100fx_spi_slave_pair_ready(unsigned int *word0, unsigned int *word1)
{
	unsigned int first = rx_pair[0];
	unsigned int second = rx_pair[1];

	if (first == SPI_RX_EMPTY || second == SPI_RX_EMPTY)
		return 0;

	*word0 = first & SPI_WORD_MASK;
	*word1 = second & SPI_WORD_MASK;
	return 1;
}

int cp100fx_spi_slave_select_active(void)
{
	return (*pDPI_PIN_STAT & DPI_PB01) == 0u;
}
