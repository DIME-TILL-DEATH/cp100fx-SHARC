#include "sdram.h"

#if CP100FX_STAGE_EXTERNAL
#include "sdram_hw.h"

/* ADSP-214xx HRM rev 1.1 tables A-3, A-4, A-9, A-13..15.
 * MT48LC16M16 on MS0, 4 banks, 13 row / 9 column, x16, CL3.
 * Conservative cycles up to 112.5 MHz. See docs/nam/production-memory.md. */
#define CCLK_DIV4 (4u << 18)
#define EP_RATIO_MASK (7u << 18)
#define PLL_BYPASS (1u << 15)
#define APPLY_DIVIDERS (1u << 9)
#define EP_STOPPED (1u << 5)
#define SD_DISABLE (1u << 2)
#define SD_POWER_UP (1u << 14)
#define SD_BUSY_MASK 0x47u /* pipeline pending, power-up, self-refresh, access */
#define SD_RAS 8u
#define SD_RP 4u
#define SD_TIMING ((5u << 27) | (4u << 24) | (3u << 17) | (1u << 16) | \
		(1u << 12) | (SD_RP << 8) | (SD_RAS << 4) | 3u)

volatile cp100fx_sdram_report_t cp100fx_sdram_report;

static unsigned int sdclk_hz(unsigned int pmctl)
{
	unsigned int m = pmctl & 63u;
	unsigned int input = CP100FX_CLKIN_HZ >> ((pmctl >> 8) & 1u);
	unsigned int vco, core;

	if ((pmctl & (PLL_BYPASS | APPLY_DIVIDERS)) || !m)
		return 0u;
	vco = 2u * m * input;
	core = vco >> (1u + ((pmctl >> 6) & 3u));
	if (vco < 200000000u || vco > 900000000u ||
			core < 100000000u || core > 450000000u)
		return 0u;
	return core / 4u;
}

static int check_word(volatile unsigned long *base, unsigned int index,
		unsigned int expected)
{
	unsigned int value = base[index];
	if (value == expected)
		return 0;
	cp100fx_sdram_report.offset = index;
	cp100fx_sdram_report.expected = expected;
	cp100fx_sdram_report.observed = value;
	return -1;
}

static int test_region(volatile unsigned long *base, unsigned int words)
{
	unsigned int bit, i, mask;
	/* Walking data bits exercise both halves of each packed x16 transfer.
	 * Write a different value elsewhere before readback (floating bus). */
	for (bit = 1u; bit != 0u; bit <<= 1)
	{
		base[0] = bit;
		base[words - 1u] = ~bit;
		if (check_word(base, 0u, bit) || check_word(base, words - 1u, ~bit))
			return -1;
	}

	/* Separate fill/verify passes detect aliased addresses over the entire
	 * allocation. Leave a zero (invalid N2P1 magic) after qualification. */
	mask = 0x55aa55aau;
	do
	{
		for (i = 0; i < words; ++i)
			base[i] = mask ^ (i * 0x10001u);
#if CP100FX_SDRAM_TEST || CP100FX_SDRAM_FULL_TEST
		/* Cover at least one 64 ms retention interval even at 450 MHz.
		 * Full startup qualification includes this delay. */
		if (mask == 0x55aa55aau)
			for (i = 0; i < 3600000u; ++i)
				WAIT_SDC();
#endif
		for (i = 0; i < words; ++i)
			if (check_word(base, i, mask ^ (i * 0x10001u)))
				return -1;
		mask = ~mask;
	} while (mask != 0x55aa55aau);
	for (i = 0; i < words; ++i)
		base[i] = 0u;
	return 0;
}

static unsigned int configure(volatile unsigned long *base, unsigned int words)
{
	unsigned int pmctl = *pPMCTL;
	unsigned int hz = sdclk_hz(pmctl);
	unsigned int i;
	volatile unsigned long dummy;

	cp100fx_sdram_report.pmctl = pmctl;
	cp100fx_sdram_report.sdclk_hz = hz;
	if (base != CP100FX_MS0_BASE || words < 2u || words > CP100FX_SDRAM_NAM_RESERVED)
		return CP100FX_SDRAM_LAYOUT_ERROR;
	if (!hz || (*pPMCTL1 & EP_STOPPED))
		return CP100FX_SDRAM_CLOCK_ERROR;
	/* Cold start only, before DMA or any external access. */
	cp100fx_sdram_report.sdctl_before = *pSDCTL;
	cp100fx_sdram_report.sdrrc_before = *pSDRRC;
	cp100fx_sdram_report.epctl_before = *pEPCTL;
	cp100fx_sdram_report.sdstat_before = CP100FX_SDSTAT0;
	cp100fx_sdram_report.sdstat = cp100fx_sdram_report.sdstat_before;
	if (cp100fx_sdram_report.sdstat_before & SD_BUSY_MASK)
		return CP100FX_SDRAM_BUSY;
	if (cp100fx_sdram_report.epctl_before & 15u)
	{
#if CP100FX_SDRAM_TEST || (CP100FX_DEV_SDRAM_ENABLED && CP100FX_USE_EXTERNAL_SDRAM)
		/* Qualified DEV_BOARD cold startup only, including CCES.
		 * Accept the observed preset with EPCKR either /2 or already
		 * /4 (trained-profile JTAG report). All other bits and SDC
		 * registers must match; SDRS alone cannot establish idleness.
		 * The /4 observation is not proof of a safe warm restart. */
		if ((pmctl != 0x00c20010u && pmctl != 0x00d20010u) ||
				hz != 100000000u ||
				cp100fx_sdram_report.epctl_before != 0xf1u ||
				cp100fx_sdram_report.sdstat_before != 8u ||
				cp100fx_sdram_report.sdctl_before != 0x2b051373u ||
				cp100fx_sdram_report.sdrrc_before != 0x304d8u ||
				CP100FX_SDSTAT0 != 8u)
			return CP100FX_SDRAM_BUSY;
		*pSDCTL = cp100fx_sdram_report.sdctl_before | SD_DISABLE;
#else
		return CP100FX_SDRAM_BUSY;
#endif
	}
	else
		*pSDCTL = SD_TIMING | SD_DISABLE;
	WAIT_SDC();
	if (!(*pSDCTL & SD_DISABLE))
		return CP100FX_SDRAM_CONFIG_ERROR;
	LATCH_DIVIDERS((pmctl & ~EP_RATIO_MASK) | CCLK_DIV4 | APPLY_DIVIDERS);
	if ((*pPMCTL & EP_RATIO_MASK) != CCLK_DIV4)
		return CP100FX_SDRAM_CLOCK_ERROR;
	*pEPCTL |= 1u; /* B0SD */
	WAIT_SDC();
	/* floor(SDCLK * 32 ms / 8192) - tRC. No speculative reads. */
	cp100fx_sdram_report.refresh = hz / 256000u - (SD_RAS + SD_RP);
	*pSDRRC = cp100fx_sdram_report.refresh;
	*pSDCTL = SD_TIMING;
	WAIT_SDC();
	cp100fx_sdram_report.control = *pSDCTL;
	if (!(*pEPCTL & 1u) || *pSDRRC != cp100fx_sdram_report.refresh ||
			(cp100fx_sdram_report.control & ~8u) != SD_TIMING)
		return CP100FX_SDRAM_CONFIG_ERROR;

	/* >= 200 us with stable clock even at the 450 MHz core limit. */
	for (i = 0; i < 12000u; ++i)
		WAIT_SDC();
	*pSDCTL = SD_TIMING | SD_POWER_UP;
	WAIT_SDC();
	dummy = base[0];
	(void)dummy;
	for (i = 0; i < 10000u; ++i)
	{
		cp100fx_sdram_report.sdstat = CP100FX_SDSTAT0;
		if (!(cp100fx_sdram_report.sdstat & SD_BUSY_MASK))
			return CP100FX_SDRAM_READY;
	}
	return CP100FX_SDRAM_TIMEOUT;
}

int cp100fx_sdram_init(volatile unsigned long *base, unsigned int words)
{
	unsigned int status;

	cp100fx_sdram_report.status = CP100FX_SDRAM_CHECKING;
	cp100fx_sdram_report.tested_words = 0u;
	cp100fx_sdram_report.sdstat = 0u;
	cp100fx_sdram_report.offset = cp100fx_sdram_report.expected = cp100fx_sdram_report.observed = 0u;
	status = configure(base, words);
	if (status == CP100FX_SDRAM_READY)
	{
#if CP100FX_SDRAM_FULL_TEST
		/* The linker reserves the first 0x3200 words for NAM. The
		 * remaining span is uninitialized and unused during startup. */
		words = CP100FX_SDRAM_WORDS;
#endif
		if (test_region(CP100FX_MS0_BASE, words) != 0)
			status = CP100FX_SDRAM_DATA_ERROR;
		else
			cp100fx_sdram_report.tested_words = words;
	}
	cp100fx_sdram_report.status = status;
	return status == CP100FX_SDRAM_READY ? 0 : -1;
}

unsigned int cp100fx_sdram_cold_words(void)
{
	return cp100fx_sdram_report.status == CP100FX_SDRAM_READY &&
		cp100fx_sdram_report.tested_words == CP100FX_SDRAM_WORDS ?
		CP100FX_SDRAM_WORDS - CP100FX_SDRAM_NAM_RESERVED : 0u;
}

volatile unsigned long *cp100fx_sdram_cold_base(void)
{

#if CP100FX_SDRAM_FULL_TEST
	return cp100fx_sdram_cold_words() ? CP100FX_MS0_BASE + CP100FX_SDRAM_NAM_RESERVED : 0;
#else
	return 0;
#endif
}
#endif
