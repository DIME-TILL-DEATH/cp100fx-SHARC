/* Host-only: full-range logic, not the physical SDRAM bus or timings. */
#include <assert.h>

#define CP100FX_SDRAM_TEST 1
#define CP100FX_SDRAM_FULL_TEST 1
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

int main(void)
{
    unsigned int i;
    const unsigned int last = CP100FX_SDRAM_WORDS - 1u;
    const unsigned int expected = 0x55aa55aau ^ (last * 0x10001u);

    region[0] = 0xabcdef01u;
    region[CP100FX_SDRAM_WORDS + 1u] = 0x12345678u;
    cold_reset();
    assert(!cp100fx_sdram_cold_words() && !cp100fx_sdram_cold_base());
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

    cold_reset();
    inject_last = 1;
    assert(cp100fx_sdram_init(CP100FX_MS0_BASE, 12789u) != 0);
    assert(cp100fx_sdram_report.status == CP100FX_SDRAM_DATA_ERROR);
    assert(cp100fx_sdram_report.offset == last);
    assert(cp100fx_sdram_report.expected == expected);
    assert(cp100fx_sdram_report.observed == (expected ^ 1u));
    assert(!cp100fx_sdram_report.tested_words);
    assert(!cp100fx_sdram_cold_words() && !cp100fx_sdram_cold_base());
    assert(region[0] == 0xabcdef01u && region[CP100FX_SDRAM_WORDS + 1u] == 0x12345678u);
    return 0;
}
