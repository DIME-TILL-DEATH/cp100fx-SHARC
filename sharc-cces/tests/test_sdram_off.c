#include <assert.h>
#include "../source/memory/sdram_pool.c"
#if CP100FX_STAGE_EXTERNAL
#error "This variant must retain internal memory"
#endif
int main(void)
{
    cp100fx_sdram_pool_stats_t s;
    cp100fx_sdram_pool_init();
    cp100fx_sdram_pool_stats(&s);
    assert(!s.capacity_words && !s.used_words && !s.free_words &&
        !s.largest_free_words && !s.allocations && !s.peak_used_words);
    assert(!cp100fx_sdram_pool_allocate(1u, 2u));
    assert(!cp100fx_sdram_pool_can_replace(1u, 2u));
    assert(!cp100fx_sdram_pool_release(1u));
    return 0;
}
