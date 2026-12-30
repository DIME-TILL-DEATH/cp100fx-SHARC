#ifndef CP100FX_SDRAM_POOL_H
#define CP100FX_SDRAM_POOL_H

/* One word is 32 bits on SHARC, NOT a C sizeof unit on the host.
 * Allocation sizes are rounded up to even words (64-bit alignment).
 * Each nonzero owner ID identifies one live allocation; IDs must be
 * unique across external-memory users, independently of the SRAM pool. */
#define CP100FX_SDRAM_POOL_MAX_ALLOCATIONS 32u

typedef struct {
    unsigned int capacity_words, used_words, free_words, largest_free_words;
    unsigned int allocations, peak_used_words;
} cp100fx_sdram_pool_stats_t;

/* CCES diagnostic mirror; foreground only, inspect with DSP halted. */
extern volatile cp100fx_sdram_pool_stats_t cp100fx_sdram_pool_report;

/* Boot only, after NAM/SDRAM qualification and before audio DMA.
 * No capacity if external SDRAM is disabled or full test failed. */
void cp100fx_sdram_pool_init(void);
/* Serialized foreground only. Replacement preflight ignores owner's old
 * block but does not mutate it. Caller must retire all ISR/DMA users before
 * release, initialize new contents before publishing, and never cache a
 * released pointer. No memory contents are accessed by the allocator. */
int cp100fx_sdram_pool_can_replace(unsigned int owner, unsigned int words);
void *cp100fx_sdram_pool_allocate(unsigned int owner, unsigned int words);
int cp100fx_sdram_pool_release(unsigned int owner);
void cp100fx_sdram_pool_stats(cp100fx_sdram_pool_stats_t *out);

#endif
