#include <def21489.h>
#include <sru.h>
#include "sru_spi_routes.h"

/*
 * PN_EB_V1A RN15/RN16 and PN_FX_V2B_Mod01 RN14D use the same DPI pins.
 * Release the SPI master boot outputs before switching to slave mode.
 * Only MISO may drive the shared bus, and only while selected.
 */
void cp100fx_configure_runtime_spi_routes(void)
{
    SRU2(LOW, DPI_PBEN01_I);
    SRU2(LOW, DPI_PBEN02_I);
    SRU2(LOW, DPI_PBEN03_I);
    SRU2(LOW, DPI_PBEN05_I);

    SRU2(DPI_PB01_O, SPI_MOSI_I);    /* PC3 */
    SRU2(SPI_MISO_O, DPI_PB02_I);    /* PC2 */
    SRU2(DPI_PB03_O, SPI_CLK_I);     /* PB13 */
    SRU2(DPI_PB05_O, SPI_DS_I);      /* PB14 (DEV_BOARD) or PA1 (MONO) */
    SRU2(SPI_MISO_PBEN_O, DPI_PBEN02_I);
}
