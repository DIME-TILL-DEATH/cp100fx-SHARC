/* Host-only: emulate register storage, not SDC operation or x16 timing. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned long pool1[32768], pool3[32768], model[696];

static unsigned long *host_dm(unsigned long a)
{
	if (a >= 0xb2000 && a < 0xba000)
		return pool1 + (a - 0xb2000);
	if (a >= 0xe0000 && a < 0xe8000)
		return pool3 + (a - 0xe0000);
	assert(a == 0xc0100);
	return model;
}
#define NAM_DM_AT(a) host_dm(a)

#ifndef CP100FX_SDRAM_TEST
#define CP100FX_SDRAM_TEST 1
#endif
#define CP100FX_SDRAM_HW_H
#define dm
#include "../source/modules/nam/pipeline/nam_pipeline_loader.c"

static unsigned int pll, gates, port, control, refresh, status;
static int stuck, disable_failed;
#define CP100FX_MS0_BASE nam_workspace.raw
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
	if (disable_failed) control &= ~SD_DISABLE;
	if (stuck && (control & SD_POWER_UP)) status = 4u;
}

int main(int argc, char **argv)
{
	unsigned long *p;
	unsigned int i;
#if !CP100FX_NAM_PROFILE
	unsigned int j;
#endif
	assert(!nam_pipeline_staging());
	assert(!cp100fx_sdram_cold_words() && !cp100fx_sdram_cold_base());
	assert(CP100FX_SDRAM_WORDS == 8388608u && CP100FX_SDRAM_NAM_RESERVED == 12800u);
	assert(!sdclk_hz(0u) && !sdclk_hz(18u | PLL_BYPASS));
	assert(!sdclk_hz(19u) && !sdclk_hz(18u | APPLY_DIVIDERS));
	assert(sdclk_hz(8u) == 50000000u);
	assert(sdclk_hz(16u) == 100000000u);
	assert(sdclk_hz(36u | 256u) == 112500000u);
	assert(sdclk_hz(16u | 64u) == 50000000u);
	assert(cp100fx_sdram_init(nam_workspace.raw + 1, 2u) == -1);
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_LAYOUT_ERROR);

	nam_workspace.raw[0] = 123ul;
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_CLOCK_ERROR);
	assert(!nam_pipeline_staging() && nam_workspace.raw[0] == 123ul);
	pll = 0x00c20010u;
	control = 0x2b051373u;
	refresh = 0x304d8u;
	status = 8u;
	/* DEV_BOARD preflight snapshot from b1b100b, B0SD already set. */
	port = 0xf1u;
	/* Each near miss must leave controller and workspace untouched. */
	for (i = 0u; i < 6u; ++i)
	{
		unsigned int *regs[] = { &port, &control, &refresh, &pll, &status, &status };
		unsigned int delta[] = { 2u, SD_POWER_UP, 1u, 1u << 18, 8u, 0x40u };
		*regs[i] ^= delta[i];
		nam_pipeline_memory_init();
		assert(cp100fx_sdram_report.status == CP100FX_SDRAM_BUSY);
		assert(!nam_pipeline_staging() && nam_workspace.raw[0] == 123ul);
		*regs[i] ^= delta[i];
		assert(control == 0x2b051373u && refresh == 0x304d8u);
		assert(port == 0xf1u && pll == 0x00c20010u);
	}
#if CP100FX_SDRAM_TEST
	disable_failed = 1;
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_CONFIG_ERROR);
	assert(pll == 0x00c20010u && nam_workspace.raw[0] == 123ul);
	disable_failed = 0;
#endif
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.epctl_before == 0xf1u);
	assert(cp100fx_sdram_report.sdstat_before == 8u);
	assert(cp100fx_sdram_report.sdctl_before == 0x2b051373u);
	assert(cp100fx_sdram_report.sdrrc_before == 0x304d8u);
#if CP100FX_SDRAM_TEST
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_READY);
	assert(refresh == 378u && control == 0x2c075483u);
	assert(pll == 0x00d20010u && nam_workspace.raw[0] == 0ul);
#else
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_BUSY);
	assert(control == 0x2b051373u && refresh == 0x304d8u);
	assert(port == 0xf1u && pll == 0x00c20010u);
#endif
	/* Second observed JTAG preset: same SDC state, EPCKR already /4.
	 * Reconstruct the preset, not the post-qualification controller. */
	nam_workspace.raw[0] = 123ul;
	pll = 0x00d20010u;
	port = 0xf1u;
	control = 0x2b051373u;
	refresh = 0x304d8u;
	status = 8u;
	/* Even with /4, reject a different refresh preset. */
	refresh ^= 1u;
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_BUSY);
	assert(!nam_pipeline_staging() && nam_workspace.raw[0] == 123ul);
	assert(pll == 0x00d20010u && control == 0x2b051373u);
	refresh ^= 1u;
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.pmctl == 0x00d20010u);
#if CP100FX_SDRAM_TEST
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_READY);
	assert(nam_pipeline_staging() && nam_workspace.raw[0] == 0ul);
	assert(pll == 0x00d20010u && refresh == 378u && control == 0x2c075483u);
#else
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_BUSY);
	assert(!nam_pipeline_staging() && nam_workspace.raw[0] == 123ul);
	assert(refresh == 0x304d8u && control == 0x2b051373u);
#endif

	nam_workspace.raw[0] = 123ul;
	pll = 0x00c20010u;
	port = 0xf0u;
	status = 0x40u; /* SDPEND, independent of the bank select check */
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_BUSY);
	assert(!nam_pipeline_staging() && nam_workspace.raw[0] == 123ul);
	assert(cp100fx_sdram_report.sdstat_before == 0x40u);
	assert(cp100fx_sdram_report.epctl_before == 0xf0u);
	status = 8u;
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_READY);
	assert(refresh == 378u && control == 0x2c075483u);
	assert(cp100fx_sdram_report.sdclk_hz == 100000000u);
	port = 0xf0u;
	nam_workspace.raw[0] = 123ul;
	pll = 18u;
	status = 0u;
	stuck = 1;
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_TIMEOUT);
	assert(cp100fx_sdram_report.sdstat == 4u);
	assert(!nam_pipeline_staging() && nam_workspace.raw[0] == 123ul);

	port = 0xf0u;
	stuck = status = 0;
	nam_pipeline_memory_init();
	assert(cp100fx_sdram_report.status == CP100FX_SDRAM_READY);
	assert(pll == (18u | CCLK_DIV4) && port == 0xf1u);
	assert(refresh == 427u && control == 0x2c075483u);
	p = nam_pipeline_staging();
	assert(p == nam_workspace.data.image);
	assert(sizeof(nam_workspace) / sizeof(*p) == 12789u);
	assert(cp100fx_sdram_report.tested_words == 12789u);
	assert(!cp100fx_sdram_cold_words() && !cp100fx_sdram_cold_base());
	for (i = 0u; i < 12789u; ++i)
		assert(nam_workspace.raw[i] == 0u);
	assert(nam_pipeline_load(p, NAM_N2P1_WORDS) == 1);
	assert(nam_pipeline_load(p + 1, NAM_N2P1_WORDS) == 1);
	p[4] = 99u;
	assert(check_word(p, 4u, 42u) == -1);
	assert(cp100fx_sdram_report.offset == 4u && cp100fx_sdram_report.expected == 42u);
	assert(cp100fx_sdram_report.observed == 99u);
	if (argc == 2 && !strcmp(argv[1], "--image"))
	{
		unsigned long saved;
		for (i = 0; i < NAM_N2P1_WORDS; ++i)
			assert(scanf("%lx", &p[i]) == 1);
		assert(nam_pipeline_load(p, NAM_N2P1_WORDS - 1) == 1);
		p[7] ^= 1ul;
		assert(nam_pipeline_load(p, NAM_N2P1_WORDS) == 2);
		saved = p[6];
		p[6] = crc_words(p + 7, NAM_N2P1_WORDS - 7);
		assert(nam_pipeline_load(p, NAM_N2P1_WORDS) == 4);
		assert(model[0] == 0);
		p[7] ^= 1ul;
		p[6] = saved;
		/* Raw layout remains independently checkable before transformation. */
		assert(nam_pipeline_load_raw(p, NAM_N2P1_WORDS) == 0);
		for (i = 0; i < SEGMENTS; ++i)
		{
			range_t r = nam_workspace.data.ranges[i];
			assert(!memcmp(host_dm(r.base), p + r.offset, r.count * sizeof(*p)));
		}
		assert(model[0] == 8 && model[1] == 23);
#if !CP100FX_NAM_PROFILE
		/* Public normal-build loader prepares folded exactly once per load.
		 * Preserve the canonical N2P1 CRC and repeat the same fresh load. */
		for (unsigned int pass = 0; pass < 2; ++pass) {
			const unsigned long *original = p + HEADER + 2;
			assert(nam_pipeline_load(p, NAM_N2P1_WORDS) == 0);
			assert(model[11+1] == 6 && model[11+5] == 6);
			assert(model[11+6] == 0xfffffffful);
			assert(model[11+7] == original[11+7] + 336);
			for (i = 1; i < 23; ++i) {
				unsigned long *d = model + 11 + 24*i;
				const unsigned long *o = original + 11 + 24*i;
				unsigned long row = 2*(d[5]+1);
				unsigned long *w = host_dm(d[7]);
				assert(d[2] == o[2]-2);
				for (j = 0; j < 3; ++j) {
					assert(w[(j+1)*row-2] == o[8+4*(j+1)]);
					assert(w[(j+1)*row-1] == o[9+4*(j+1)]);
				}
			}
			assert(p[6] == saved && crc_words(p+7, NAM_N2P1_WORDS-7) == saved);
		}
#endif
	}
	return 0;
}
