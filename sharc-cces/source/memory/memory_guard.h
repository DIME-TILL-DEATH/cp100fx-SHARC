#ifndef CP100FX_MEMORY_GUARD_H
#define CP100FX_MEMORY_GUARD_H

#include "../config.h"

/* CCES Debug/Release opt into the owner-qualified DEV_BOARD only.
 * Plain host builds and other hardware retain internal staging. Set
 * CP100FX_USE_EXTERNAL_SDRAM=0 to recover the internal DEV_BOARD build. */
#ifndef CP100FX_DEV_SDRAM_DEFAULT
#define CP100FX_DEV_SDRAM_DEFAULT 0
#endif
#if defined(DEV_BOARD) && CP100FX_DEV_SDRAM_DEFAULT
#define CP100FX_DEV_SDRAM_ENABLED 1
#else
#define CP100FX_DEV_SDRAM_ENABLED 0
#endif
#ifndef CP100FX_SDRAM_TEST
#define CP100FX_SDRAM_TEST 0
#endif
#ifndef CP100FX_USE_EXTERNAL_SDRAM
#define CP100FX_USE_EXTERNAL_SDRAM CP100FX_DEV_SDRAM_ENABLED
#endif
#if CP100FX_SDRAM_TEST && !defined(DEV_BOARD)
#error "SDRAM test requires DEV_BOARD"
#endif
#if CP100FX_USE_EXTERNAL_SDRAM && !CP100FX_DEV_SDRAM_ENABLED && (!defined(CP100FX_SDRAM_TIMING_VERIFIED) || CP100FX_SDRAM_TIMING_VERIFIED != 1)
#error "Verify MS0 wiring, speed grade and timing before enabling production SDRAM"
#endif
#define CP100FX_STAGE_EXTERNAL (CP100FX_SDRAM_TEST || CP100FX_USE_EXTERNAL_SDRAM)
#ifndef CP100FX_SDRAM_FULL_TEST
#define CP100FX_SDRAM_FULL_TEST (CP100FX_DEV_SDRAM_ENABLED && CP100FX_USE_EXTERNAL_SDRAM)
#endif
#if CP100FX_SDRAM_FULL_TEST && !CP100FX_STAGE_EXTERNAL
#error "Full SDRAM test requires an external SDRAM configuration"
#endif
#if CP100FX_DEV_SDRAM_ENABLED && CP100FX_USE_EXTERNAL_SDRAM && !CP100FX_SDRAM_FULL_TEST
#error "Default DEV_BOARD SDRAM requires full startup qualification"
#endif

#endif
