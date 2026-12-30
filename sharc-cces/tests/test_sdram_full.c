/* Host-only: full-range logic, not the physical SDRAM bus or timings. */
#include <assert.h>

#ifndef CP100FX_DEV_SDRAM_DEFAULT
#define CP100FX_SDRAM_TEST 1
#define CP100FX_SDRAM_FULL_TEST 1
#endif
#define CP100FX_SDRAM_HW_H
#include "../source/memory/sdram.h"

static unsigned long region[CP100FX_SDRAM_WORDS + 2u];
static unsigned int pll, gates, port, control, refresh, status;
static int inject_last;
#define CP100FX_MS0_BASE (region + 1)
#define pPMCTL (&pll)
#define pPMCTL1 (&gates)
#define pEPCTL (&port)
#define pSDCTL (&control)
#define pSDRRC (&refresh)
#define CP100FX_SDSTAT0 status
#define LATCH_DIVIDERS(value) (pll = (value) & ~APPLY_DIVIDERS)
static void wait_sdc(void);
#define WAIT_SDC() wait_sdc()
#include "../source/memory/sdram.c"
#include "../source/memory/sdram_pool.c"

static void wait_sdc(void)
{
    /* Inject after the first complete fill, during the retention wait. */
    if (inject_last && (control & SD_POWER_UP) && region[1] == 0x55aa55aau) {
        region[CP100FX_SDRAM_WORDS] ^= 1u;
        inject_last = 0;
    }
}

static void cold_reset(void)
{
    pll = 0x00c20010u;
    gates = control = refresh = status = 0;
    port = 0xf0u;
}

static void pool_test(void)
{
    const unsigned int total = CP100FX_SDRAM_WORDS - CP100FX_SDRAM_NAM_RESERVED;
    unsigned long *first = (unsigned long *)cp100fx_sdram_cold_base();
    cp100fx_sdram_pool_stats_t s;
    unsigned int i;
    cp100fx_sdram_pool_init();
    cp100fx_sdram_pool_stats(&s);
    assert(s.capacity_words == total && s.free_words == total && s.largest_free_words == total);
    assert(!s.used_words && !s.allocations && !s.peak_used_words);
    assert(!cp100fx_sdram_pool_allocate(0u, 4u));
    assert(!cp100fx_sdram_pool_allocate(1u, 0u));
    assert(!cp100fx_sdram_pool_allocate(1u, ~0u));
    assert(!cp100fx_sdram_pool_release(0u));
    assert(!cp100fx_sdram_pool_release(99u));
    assert(cp100fx_sdram_pool_allocate(1u, 3u) == first);
    assert(!cp100fx_sdram_pool_allocate(1u, 2u));
    assert(cp100fx_sdram_pool_allocate(2u, 4u) == first + 4u);
    assert(cp100fx_sdram_pool_allocate(3u, total - 8u) == first + 8u);
    first[0] = 123u;
    first[4] = 456u;
    first[total - 1u] = 789u;
    assert(!cp100fx_sdram_pool_allocate(4u, 1u));
    assert(cp100fx_sdram_pool_release(1u));
    assert(cp100fx_sdram_pool_release(3u));
    cp100fx_sdram_pool_stats(&s);
    assert(s.used_words == 4u && s.free_words == total - 4u &&
        s.largest_free_words == total - 8u && s.allocations == 1u &&
        s.peak_used_words == total);
    assert(!cp100fx_sdram_pool_can_replace(4u, total - 4u));
    assert(cp100fx_sdram_pool_can_replace(2u, total));
    assert(cp100fx_sdram_pool_allocate(4u, 2u) == first); /* best-fit */
    assert(first[0] == 123u && first[4] == 456u && first[total - 1u] == 789u);
    assert(cp100fx_sdram_pool_release(4u));
    assert(cp100fx_sdram_pool_release(2u));
    assert(!cp100fx_sdram_pool_release(2u));
    assert(cp100fx_sdram_pool_allocate(5u, total) == first);
    assert(cp100fx_sdram_pool_release(5u));
    for (i = 1u; i <= CP100FX_SDRAM_POOL_MAX_ALLOCATIONS; ++i)
        assert(cp100fx_sdram_pool_allocate(i, 1u) == first + 2u * (i - 1u));
    assert(!cp100fx_sdram_pool_allocate(i, 1u));
    assert(!cp100fx_sdram_pool_can_replace(i, 1u));
    assert(cp100fx_sdram_pool_can_replace(1u, 2u));
    for (i = 1u; i <= CP100FX_SDRAM_POOL_MAX_ALLOCATIONS; ++i)
        assert(cp100fx_sdram_pool_release(i));
    cp100fx_sdram_pool_stats(&s);
    assert(s.free_words == total && s.largest_free_words == total && !s.allocations);
    assert(CP100FX_MS0_BASE[CP100FX_SDRAM_NAM_RESERVED - 1u] == 0u);
}

int main(void)
{
    unsigned int i;
    const unsigned int last = CP100FX_SDRAM_WORDS - 1u;
    const unsigned int expected = 0x55aa55aau ^ (last * 0x10001u);

    region[0] = 0xabcdef01u;
    region[CP100FX_SDRAM_WORDS + 1u] = 0x12345678u;
    cold_reset();
    assert(!cp100fx_sdram_cold_words() && !cp100fx_sdram_cold_base());
    cp100fx_sdram_pool_init();
    assert(!cp100fx_sdram_pool_allocate(1u, 1u));
    assert(cp100fx_sdram_init(CP100FX_MS0_BASE + 1, 12789u) != 0);
    assert(cp100fx_sdram_report.status == CP100FX_SDRAM_LAYOUT_ERROR);
    assert(cp100fx_sdram_init(CP100FX_MS0_BASE, 12789u) == 0);
    assert(cp100fx_sdram_report.status == CP100FX_SDRAM_READY);
    assert(cp100fx_sdram_report.tested_words == CP100FX_SDRAM_WORDS);
    assert(cp100fx_sdram_cold_words() == 8375808u);
    assert(cp100fx_sdram_cold_base() == CP100FX_MS0_BASE + 0x3200u);
    for (i = 0u; i < CP100FX_SDRAM_WORDS; ++i)
        assert(CP100FX_MS0_BASE[i] == 0u);
    assert(region[0] == 0xabcdef01u && region[CP100FX_SDRAM_WORDS + 1u] == 0x12345678u);

    pool_test();
    cold_reset();
    /* Exact observed CCES preset also accepted in normal DEV_BOARD. */
    port = 0xf1u; status = 8u; control = 0x2b051373u; refresh = 0x304d8u;
    inject_last = 1;
    assert(cp100fx_sdram_init(CP100FX_MS0_BASE, 12789u) != 0);
    assert(cp100fx_sdram_report.status == CP100FX_SDRAM_DATA_ERROR);
    assert(cp100fx_sdram_report.offset == last);
    assert(cp100fx_sdram_report.expected == expected);
    assert(cp100fx_sdram_report.observed == (expected ^ 1u));
    assert(!cp100fx_sdram_report.tested_words);
    assert(!cp100fx_sdram_cold_words() && !cp100fx_sdram_cold_base());
    cp100fx_sdram_pool_init();
    assert(!cp100fx_sdram_pool_allocate(1u, 1u));
    assert(!cp100fx_sdram_pool_report.capacity_words);
    assert(region[0] == 0xabcdef01u && region[CP100FX_SDRAM_WORDS + 1u] == 0x12345678u);
    return 0;
}
