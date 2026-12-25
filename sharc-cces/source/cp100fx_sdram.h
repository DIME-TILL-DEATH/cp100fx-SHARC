#ifndef CP100FX_SDRAM_H
#define CP100FX_SDRAM_H

#include "cp100fx_memory_guard.h"

enum {
	CP100FX_SDRAM_OFF, CP100FX_SDRAM_CHECKING, CP100FX_SDRAM_READY,
	CP100FX_SDRAM_LAYOUT_ERROR, CP100FX_SDRAM_CLOCK_ERROR,
	CP100FX_SDRAM_BUSY, CP100FX_SDRAM_CONFIG_ERROR,
	CP100FX_SDRAM_TIMEOUT, CP100FX_SDRAM_DATA_ERROR
};

/* Internal SRAM only. Read from CCES after a cold start. */
typedef struct {
	unsigned int status, pmctl, sdclk_hz, refresh, control, sdstat;
	unsigned int offset, expected, observed;
	unsigned int epctl_before, sdstat_before, sdctl_before, sdrrc_before;
} cp100fx_sdram_report_t;
#if CP100FX_STAGE_EXTERNAL
extern volatile cp100fx_sdram_report_t cp100fx_sdram_report;

/* Destructive, once after reset and before starting any audio or SPI DMA. */
int cp100fx_sdram_init(volatile unsigned long *base, unsigned int words);
#endif

#endif
