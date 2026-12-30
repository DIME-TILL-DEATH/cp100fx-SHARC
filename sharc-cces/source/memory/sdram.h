#ifndef CP100FX_SDRAM_H
#define CP100FX_SDRAM_H

#include "memory_guard.h"

#include "../control/wire.h"

/* MT48LC16M16: 16M x16 = 8M normal 32-bit words on MS0. */
#define CP100FX_SDRAM_WORDS 0x800000u
#define CP100FX_SDRAM_NAM_RESERVED 0x3200u

/* Internal SRAM only. Read from CCES after a cold start. */
typedef struct {
	unsigned int status, pmctl, sdclk_hz, refresh, control, sdstat;
	unsigned int offset, expected, observed;
	unsigned int tested_words;
	unsigned int epctl_before, sdstat_before, sdctl_before, sdrrc_before;
} cp100fx_sdram_report_t;
#if CP100FX_STAGE_EXTERNAL
extern volatile cp100fx_sdram_report_t cp100fx_sdram_report;

/* Destructive, once after reset and before starting any audio or SPI DMA. */
int cp100fx_sdram_init(volatile unsigned long *base, unsigned int words);

/* One unallocated cold span, not a heap. A future foreground owner must
 * partition it before use. NULL/zero until full qualification passes. */
volatile unsigned long *cp100fx_sdram_cold_base(void);
unsigned int cp100fx_sdram_cold_words(void);
#endif

#endif
