#pragma once
/* Distinct route tokens, independent of CCES numeric encodings. */
enum {
    LOW, DPI_PB01_O, DPI_PB03_O, DPI_PB05_O, SPI_MISO_O, SPI_MISO_PBEN_O,
    SPI_MOSI_I, SPI_CLK_I, SPI_DS_I, DPI_PB02_I,
    DPI_PBEN01_I, DPI_PBEN02_I, DPI_PBEN03_I, DPI_PBEN05_I, ROUTE_COUNT
};
static int routes[ROUTE_COUNT];
#define SRU2(source, sink) (routes[sink] = (source))
