#include "../config.h"
#include "spi_port.h"
#if DSP_SPI_CONTROL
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
#define SPI_DMA_ERROR (1u << 14)
#define CS_RISE (1u << 5) /* MISCB0 -> DPI_INT_05, HRM 10-12, A-9 */
#ifndef SPI_IOP
#define SPI_IOP(address) (*(volatile unsigned int *)(address))
#endif

unsigned int port_cycles(void) { return __builtin_emuclk(); }
int port_selected(void) { return (*pDPI_PIN_STAT & DPI_PB01) == 0; }
int port_released(void) { return (SPI_IOP(0x1c32u) & CS_RISE) != 0; }
void port_signal(int high) { board_ready_high(high); }

void port_stop(void)
{
    *pSPICTL = 0u;
    *pSPIDMAC = FIFOFLSH;
    *pSPICTL = RXFLSH | TXFLSH;
    *pSPISTAT = 0x56u; /* RW1C: MME, TUNF, ROVF, TXCOL */
    *pSPIDMAC = 0u;
}

void port_init(void)
{
    port_stop();
    *pSPIFLG = 0u;
    *pSPIBAUD = 0u;
    cp100fx_configure_runtime_spi_routes();
    /* SRU2_INPUT4 bits 19:15 = DPI_PB01_O (2). DPI_IRPTL is read-to-clear.
     * CPU DPI interrupt remains masked. This is the sole DPI latch consumer. */
    SPI_IOP(0x1c04u) = (SPI_IOP(0x1c04u) & ~(31u << 15)) | (2u << 15);
    SPI_IOP(0x1c35u) |= CS_RISE;
}

void port_arm(volatile unsigned int *buffer, unsigned int length, int transmit)
{
    *pSPICTL = SLAVE_CTL;
    *pIISPI = (unsigned int)buffer;
    *pIMSPI = 1u;
    *pCSPI = length;
    *pSPIDMAC = SPIDEN | (transmit ? 0u : SPIRCV);
}

int port_tx_primed(void)
{
    return (*pSPISTAT & TX_FULL) != 0u;
}

int port_complete(int transmit)
{
    unsigned int status = *pSPISTAT;
    /* The unused direction can legitimately underflow/overflow. In RX mode
     * an additional complete octet after the programmed count is an error. */
    unsigned int errors = transmit ? TX_UNDERFLOW | TX_COLLISION
                                   : RX_PENDING | RX_OVERFLOW;
    return (status & EXTERNAL_DONE) && !(status & errors) &&
           !(*pSPIDMAC & (SPI_DMA_ERROR | DMA_FIFO_STATUS)) && *pCSPI == 0u;
}
#endif
