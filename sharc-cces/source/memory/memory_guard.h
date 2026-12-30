#ifndef CP100FX_MEMORY_GUARD_H
#define CP100FX_MEMORY_GUARD_H

#include "../config.h"

/* The SDRAM test configuration is for destructive JTAG qualification.
 * Regular builds require explicit sign-off for the fitted part and wiring. */
#ifndef CP100FX_SDRAM_TEST
#define CP100FX_SDRAM_TEST 0
#endif
#ifndef CP100FX_USE_EXTERNAL_SDRAM
#define CP100FX_USE_EXTERNAL_SDRAM 0
#endif
#if CP100FX_SDRAM_TEST && !defined(DEV_BOARD)
#error "SDRAM test requires DEV_BOARD"
#endif
#if CP100FX_USE_EXTERNAL_SDRAM && (!defined(CP100FX_SDRAM_TIMING_VERIFIED) || CP100FX_SDRAM_TIMING_VERIFIED != 1)
#error "Verify MS0 wiring, speed grade and timing before enabling production SDRAM"
#endif
#define CP100FX_STAGE_EXTERNAL (CP100FX_SDRAM_TEST || CP100FX_USE_EXTERNAL_SDRAM)
#ifndef CP100FX_SDRAM_FULL_TEST
#define CP100FX_SDRAM_FULL_TEST 0
#endif
#if CP100FX_SDRAM_FULL_TEST && !CP100FX_STAGE_EXTERNAL
#error "Full SDRAM test requires an external SDRAM configuration"
#endif

#endif
