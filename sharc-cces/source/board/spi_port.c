#include "../config.h"
#include "spi_port.h"
#include <Cdef21489.h>
#include <def21489.h>
#include <sysreg.h>
#include "sru_spi_routes.h"
#include "sru_data_routes.h"

/* ADSP-214xx HRM A-115..118. WL=00, PACKEN=SGN=0, one octet per word.
 * Explicit bit positions avoid identically named status bits on other ports. */
#define SLAVE_CTL (SPIEN | ISSEN | TIMOD2 | SENDZ | MSBF | CPHASE | CLKPL)
#define EXTERNAL_DONE (1u << 7)
#define TX_FULL (1u << 3)
#define RX_PENDING (1u << 5)
#define RX_OVERFLOW (1u << 4)
#define TX_UNDERFLOW (1u << 2)
#define TX_COLLISION (1u << 6)
#define DMA_FIFO_STATUS (3u << 12)
#define MODE_FAULT (1u << 1)
#define DMA_RX_OVERFLOW (1u << 9)
#define DMA_TX_UNDERFLOW (1u << 10)
#define DMA_MODE_FAULT (1u << 11)
#define DMA_ACTIVE (1u << 15)
#define RX_EMPTY 0xffffffffu /* impossible for WL8 with SGN=0 */
#define CS_RISE (1u << 5) /* MISCB0 -> DPI_INT_05, HRM 10-12, A-9 */
#ifndef SPI_IOP
#define SPI_IOP(address) (*(volatile unsigned int *)(address))
#endif

/* A receive count alone is not proof that the last word reached memory.
 * Use the same sentinel technique as the earlier SPI slave implementation. */
static volatile unsigned int *rxLast;

unsigned int port_cycles(void) { return __builtin_emuclk(); }
int port_selected(void) { return (*pDPI_PIN_STAT & DPI_PB05) == 0; }
int port_released(void) { return (SPI_IOP(0x1c32u) & CS_RISE) != 0; }
void port_signal(int high) { board_ready_high(high); }

void port_stop(void)
{
    /* HRM, Programming Model: disable SPI and DMA, flush DMA FIFO,
     * flush both peripheral buffers, clear sticky errors, then reconfigure.
     * SCK is stopped by the MCU between header and body. */
    *pSPICTL = 0u;
    *pSPIDMAC = 0u;
    *pSPIDMAC = FIFOFLSH;
    *pSPICTL = RXFLSH | TXFLSH;
    *pSPISTAT = MODE_FAULT | TX_UNDERFLOW | RX_OVERFLOW | TX_COLLISION;
    *pSPIDMAC = 0u;
    *pSPICTL = 0u;
    rxLast = 0;
}

void port_init(void)
{
    port_stop();
    *pSPIFLG = 0u;
    *pSPIBAUD = 0u;
    cp100fx_configure_runtime_spi_routes();
    /* SRU2_INPUT4 bits 19:15 = DPI_PB05_O (6). DPI_IRPTL is read-to-clear.
     * CPU DPI interrupt remains masked. This is the sole DPI latch consumer. */
    SPI_IOP(0x1c04u) = (SPI_IOP(0x1c04u) & ~(31u << 15)) | (6u << 15);
    /* Do not mistake the falling edge that begins a frame for release.
     * Boot ROM/JTAG may have left the falling-edge mask configured. */
    SPI_IOP(0x1c34u) &= ~CS_RISE;
    SPI_IOP(0x1c35u) |= CS_RISE;
}

void port_arm(volatile unsigned int *buffer, unsigned int length, int transmit)
{
    rxLast = 0;
    if (!transmit && length) {
        rxLast = buffer + length - 1u;
        *rxLast = RX_EMPTY;
    }
    /* DMA parameter registers are programmed with DMA disabled. Enable
     * the SPI peripheral before enabling its DMA (HRM, DMA Transfers). */
    *pIISPI = (unsigned int)buffer;
    *pIMSPI = 1u;
    *pCSPI = length;
    *pSPICTL = SLAVE_CTL;
    *pSPIDMAC = SPIDEN | (transmit ? 0u : SPIRCV);
}

int port_tx_primed(void)
{
    unsigned int status = *pSPISTAT;
    unsigned int dma = *pSPIDMAC;
    if ((status & (MODE_FAULT | TX_UNDERFLOW | TX_COLLISION)) ||
        (dma & (DMA_MODE_FAULT | DMA_TX_UNDERFLOW)))
        return 0;
    /* A short response can already be in the shifter with TXS clear.
     * A zero count plus drained, idle DMA is also a valid prime. */
    return (status & TX_FULL) ||
           (*pCSPI == 0u && !(dma & (DMA_FIFO_STATUS | DMA_ACTIVE)));
}

int port_complete(int transmit)
{
    unsigned int status = *pSPISTAT;
    unsigned int dma = *pSPIDMAC;
    if (*pCSPI != 0u || (dma & DMA_FIFO_STATUS) ||
        (status & MODE_FAULT) || (dma & DMA_MODE_FAULT))
        return 0;

    /* SPI is full duplex on the wire, but DMA is only RX or TX.
     * The unused direction can legitimately underflow/overflow. Do not
     * use the combined SPIERRS flag as a completion condition. */
    if (transmit) {
        /* DMA count alone only proves that data left internal RAM.
         * SPIFE is required for actual completion on the external bus. */
        return (status & EXTERNAL_DONE) &&
               !(status & (TX_UNDERFLOW | TX_COLLISION)) &&
               !(dma & DMA_TX_UNDERFLOW);
    }

    /* RX data in memory proves the external words have arrived. Do not
     * require an additional SPIFE transition. Reject excess octets or
     * real receive errors before allowing the header/body to be used. */
    return rxLast && *rxLast <= 0xffu &&
           !(status & (RX_PENDING | RX_OVERFLOW)) &&
           !(dma & DMA_RX_OVERFLOW);
}
