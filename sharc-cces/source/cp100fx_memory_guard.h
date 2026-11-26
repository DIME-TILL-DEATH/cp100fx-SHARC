#ifndef CP100FX_MEMORY_GUARD_H
#define CP100FX_MEMORY_GUARD_H

/*
 * The starter uses only CCES-generated on-chip memory placement. External
 * SDRAM must stay disabled until exact device timing and startup are verified.
 */
#if defined(CP100FX_USE_EXTERNAL_SDRAM) && \
	!defined(CP100FX_SDRAM_TIMING_VERIFIED)
#error "External SDRAM is blocked until board timing and startup are verified"
#endif

#endif
