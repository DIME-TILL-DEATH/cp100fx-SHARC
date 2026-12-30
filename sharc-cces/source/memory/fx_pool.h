#ifndef CP100FX_FX_POOL_H
#define CP100FX_FX_POOL_H

#include <stddef.h>

/* Shared internal SRAM budget, in float32 words, NOT C sizeof units.
 * Two regions because SHARC's banks are physically disjoint. */
#define CP100FX_FX_PRIMARY_WORDS 5632u
#define CP100FX_FX_SECONDARY_WORDS 3072u
#define CP100FX_FX_MAX_ALLOCATIONS 16u

typedef struct {
    size_t capacity, used, largest_free; /* C sizeof units */
    unsigned int allocations;
} cp100fx_fx_pool_stats_t;

/* Serialized foreground only. One allocation per nonzero slot ID.
 * Init only before DMA or while the entire chain is quiesced. */
void cp100fx_fx_pool_init(void);
/* Preflight as if the specified owner's old allocation were released.
 * No state mutation. No allocation spans two physical banks. */
int cp100fx_fx_pool_can_replace(unsigned int owner, size_t size);
void *cp100fx_fx_pool_allocate(unsigned int owner, size_t size);
int cp100fx_fx_pool_release(unsigned int owner);
void cp100fx_fx_pool_stats(cp100fx_fx_pool_stats_t *out);

#endif
