#include <def21489.h>
#include <sru.h>

/*
 * Runtime SPIA wiring from the Rev. 3A sheet:
 *   DPI_P01 <- STM32 PA1 / ADSP_CS (slave select input)
 *   DPI_P02 <- STM32 PC3 / MOSI
 *   DPI_P03 -> STM32 PC2 / MISO
 *   DPI_P04 <- STM32 PB13 / SCK
 *
 * This is the SRU2 routing only. The caller must configure SPIA itself as
 * 16-bit, MSB-first, mode-3 slave and must not drive the select pin.
 */
void cp100fx_configure_runtime_spi_routes(void)
{
	SRU2(DPI_PB02_O, SPI_MOSI_I);
	SRU2(SPI_MISO_O, DPI_PB03_I);
	SRU2(DPI_PB04_O, SPI_CLK_I);
	SRU2(DPI_PB01_O, SPI_DS_I);

	SRU2(DPI_LOW, DPI_PBEN01_I);
	SRU2(DPI_LOW, DPI_PBEN02_I);
	SRU2(SPI_MISO_PBEN_O, DPI_PBEN03_I);
	SRU2(DPI_LOW, DPI_PBEN04_I);
}
