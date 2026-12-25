#ifndef CP100FX_MEMORY_GUARD_H
#define CP100FX_MEMORY_GUARD_H

#include "cp100fx_config.h"

/* Standalone SDRAM configuration is for destructive JTAG qualification.
 * Regular builds require explicit sign-off for the fitted part and wiring. */
#ifndef CP100FX_SDRAM_BRINGUP
#define CP100FX_SDRAM_BRINGUP 0
#endif
#ifndef CP100FX_USE_EXTERNAL_SDRAM
#define CP100FX_USE_EXTERNAL_SDRAM 0
#endif
#if CP100FX_SDRAM_BRINGUP && (!CP100FX_STANDALONE_BRINGUP || !defined(DEV_BOARD))
#error "SDRAM bring-up requires standalone DEV_BOARD"
#endif
#if CP100FX_USE_EXTERNAL_SDRAM && (!defined(CP100FX_SDRAM_TIMING_VERIFIED) || CP100FX_SDRAM_TIMING_VERIFIED != 1)
#error "Verify MS0 wiring, speed grade and timing before enabling production SDRAM"
#endif
#define CP100FX_STAGE_EXTERNAL (CP100FX_SDRAM_BRINGUP || CP100FX_USE_EXTERNAL_SDRAM)

#endif
