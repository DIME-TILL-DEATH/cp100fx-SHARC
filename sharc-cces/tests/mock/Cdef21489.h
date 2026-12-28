/* Host register storage only. No emulation of DMA or read/clear side effects. */
static volatile unsigned int ctl, dma, stat, flags, baud, idx, stride, count, pins;
static volatile unsigned int dpi[0x40];
#define SPI_IOP(addr) dpi[(addr) - 0x1c00u]
#define pSPICTL (&ctl)
#define pSPIDMAC (&dma)
#define pSPISTAT (&stat)
#define pSPIFLG (&flags)
#define pSPIBAUD (&baud)
#define pIISPI (&idx)
#define pIMSPI (&stride)
#define pCSPI (&count)
#define pDPI_PIN_STAT (&pins)
