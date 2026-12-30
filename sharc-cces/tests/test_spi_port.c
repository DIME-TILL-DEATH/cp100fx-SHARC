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
    dpi[0x34] = 0x24; /* stale falling-edge enable from a previous use */
    for (unsigned i = 0; i < ROUTE_COUNT; ++i) routes[i] = -1;
    port_init();
    assert(mock_spi_dma == 0 && stat == 0x56);
    assert(routes[SPI_MOSI_I] == DPI_PB01_O && routes[DPI_PB02_I] == SPI_MISO_O);
    assert(routes[SPI_CLK_I] == DPI_PB03_O && routes[SPI_DS_I] == DPI_PB05_O);
    assert(routes[DPI_PBEN01_I] == LOW && routes[DPI_PBEN02_I] == SPI_MISO_PBEN_O);
    assert(routes[DPI_PBEN03_I] == LOW && routes[DPI_PBEN05_I] == LOW);
    assert(dpi[4] == ((~(31u << 15)) | (6u << 15)));
    assert(dpi[0x35] == 0x24 && dpi[0x34] == 4 && port_cycles() == 12345);
    pins = DPI_PB05;
    assert(!port_selected() && !port_released());
    pins = 1; /* MOSI high with CS still low */
    dpi[0x32] = 0x20;
    assert(port_selected() && port_released());
    port_arm(buf, 2, 0);
    assert(ctl == 0x4e16 && mock_spi_dma == 3 && stride == 1 && count == 2);
    assert(buf[1] == RX_EMPTY);
    stat = EXTERNAL_DONE;
    assert(!port_complete(0)); /* count not finished */
    count = 0;
    assert(!port_complete(0)); /* last word not yet in memory */
    buf[0] = 0x80;
    buf[1] = 0x00;
    stat = TX_UNDERFLOW; /* unused TX direction, no SPIFE */
    mock_spi_dma = SPIDEN | SPIRCV | DMA_TX_UNDERFLOW | 0x4000u;
    assert(port_complete(0));
    stat |= RX_PENDING;
    assert(!port_complete(0));
    stat = RX_OVERFLOW;
    assert(!port_complete(0));
    stat = 0;
    mock_spi_dma = SPIDEN | SPIRCV | DMA_RX_OVERFLOW;
    assert(!port_complete(0));
    mock_spi_dma = SPIDEN | SPIRCV | 0x2000u;
    assert(!port_complete(0)); /* unexpected data still in FIFO */
    mock_spi_dma = SPIDEN | SPIRCV | DMA_MODE_FAULT;
    assert(!port_complete(0));
    mock_spi_dma = SPIDEN | SPIRCV;
    stat = MODE_FAULT;
    assert(!port_complete(0));
    port_stop();
    assert(!mock_spi_dma && !ctl && !rxLast);
    port_arm(buf, 32, 1);
    assert(ctl == 0x4e16 && mock_spi_dma == 1 && count == 32);
    stat = 0;
    assert(!port_tx_primed());
    stat = TX_FULL;
    assert(port_tx_primed());
    stat |= TX_UNDERFLOW;
    assert(!port_tx_primed());
    stat = TX_FULL;
    mock_spi_dma |= DMA_TX_UNDERFLOW;
    assert(!port_tx_primed());
    mock_spi_dma = SPIDEN;
    port_signal(1);
    assert(ready);
    count = 0;
    stat = RX_OVERFLOW | RX_PENDING;
    mock_spi_dma = SPIDEN | DMA_RX_OVERFLOW | 0x4000u;
    assert(!port_complete(1)); /* still need external completion */
    stat |= EXTERNAL_DONE;
    assert(port_complete(1)); /* unused RX direction */
    stat |= TX_UNDERFLOW;
    assert(!port_complete(1));
    stat = EXTERNAL_DONE | TX_COLLISION;
    assert(!port_complete(1));
    stat = EXTERNAL_DONE;
    mock_spi_dma = SPIDEN | DMA_TX_UNDERFLOW;
    assert(!port_complete(1));
    mock_spi_dma = SPIDEN | DMA_MODE_FAULT;
    assert(!port_complete(1));
    mock_spi_dma = SPIDEN | 0x2000u;
    assert(!port_complete(1));
    port_stop();
    port_arm(buf, 1, 1);
    stat = 0;
    assert(!port_tx_primed());
    count = 0;
    mock_spi_dma = SPIDEN | DMA_ACTIVE;
    assert(!port_tx_primed());
    mock_spi_dma = SPIDEN | 0x2000u;
    assert(!port_tx_primed());
    mock_spi_dma = SPIDEN;
    assert(port_tx_primed()); /* single octet already in shifter */
    assert(!port_complete(1)); /* no external clocks yet */
    stat = EXTERNAL_DONE;
    assert(port_complete(1));
    port_signal(0);
    assert(!ready);
    puts("SPIA register model PASS");
    return 0;
}
