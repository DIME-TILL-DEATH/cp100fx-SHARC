#include <assert.h>
#include <stdio.h>
#include "../source/board/spi_port.c"

#include "../source/board/sru_spi_routes.c"

static int ready;
void board_ready_high(int high) { ready = high; }

int main(void)
{
    volatile unsigned int buf[32];
    dpi[4] = ~0u;
    dpi[0x35] = 4;
    for (unsigned i = 0; i < ROUTE_COUNT; ++i) routes[i] = -1;
    port_init();
    assert(dma == 0 && stat == 0x56);
    assert(routes[SPI_MOSI_I] == DPI_PB01_O && routes[DPI_PB02_I] == SPI_MISO_O);
    assert(routes[SPI_CLK_I] == DPI_PB03_O && routes[SPI_DS_I] == DPI_PB05_O);
    assert(routes[DPI_PBEN01_I] == LOW && routes[DPI_PBEN02_I] == SPI_MISO_PBEN_O);
    assert(routes[DPI_PBEN03_I] == LOW && routes[DPI_PBEN05_I] == LOW);
    assert(dpi[4] == ((~(31u << 15)) | (6u << 15)));
    assert(dpi[0x35] == 0x24 && port_cycles() == 12345);
    pins = DPI_PB05;
    assert(!port_selected() && !port_released());
    pins = 1; /* MOSI high with CS still low */
    dpi[0x32] = 0x20;
    assert(port_selected() && port_released());
    port_arm(buf, 2, 0);
    assert(ctl == 0x4e16 && dma == 3 && stride == 1 && count == 2);
    stat = 128;
    assert(!port_complete(0));
    count = 0;
    stat = 4; /* unused TX underrun, no SPIFE */
    assert(!port_complete(0));
    stat |= 128;
    assert(port_complete(0));
    stat |= 32;
    assert(!port_complete(0));
    stat = 128 | 16;
    assert(!port_complete(0));
    stat = 128;
    dma |= 0x2000;
    assert(!port_complete(0)); /* unexpected data still in FIFO */
    port_stop();
    assert(!dma && !(ctl & SPIEN));
    port_arm(buf, 32, 1);
    assert(ctl == 0x4e16 && dma == 1 && count == 32);
    stat = 0;
    assert(!port_tx_primed());
    stat = 8;
    assert(port_tx_primed());
    port_signal(1);
    assert(ready);
    count = 0;
    stat = 128 | 16 | 32; /* unused RX */
    assert(port_complete(1));
    stat |= 4;
    assert(!port_complete(1));
    stat = 128 | 64;
    assert(!port_complete(1));
    stat = 128;
    dma |= 0x4000;
    assert(!port_complete(1) && !port_complete(0));
    port_signal(0);
    assert(!ready);
    puts("SPIA register model PASS");
    return 0;
}
