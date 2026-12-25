/* Shared by C and assembler. This profiling branch defaults to the A/B/C
 * test, including workspaces with cached Release project options. */
#ifndef CP100FX_NAM_PROFILE
#if defined(_DEBUG) || (defined(CP100FX_SDRAM_BRINGUP) && CP100FX_SDRAM_BRINGUP)
#define CP100FX_NAM_PROFILE 0
#else
#define CP100FX_NAM_PROFILE 1
#endif
#endif
