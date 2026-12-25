#include <Cdef21489.h>
#include <def21489.h>
#include <interrupt.h>
#include <stdbool.h>
#include <stdint.h>
#include <services/int/adi_int.h>

#include "cp100fx_audio.h"
#include "cp100fx_audio_hw.h"
#include "cp100fx_config.h"
#include "cp100fx_platform.h"
#include "cp100fx_sru_data_routes.h"

#define FRAMES CP100FX_AUDIO_BLOCK_FRAMES
#define BLOCK_WORDS (2u * FRAMES) /* interleaved L,R words per half-buffer */

/* Chain pointer register/TCB word: 19-bit address plus PCI (interrupt on completion). */
#define DMA_PTR_MASK 0x0007ffffu
#define DMA_PCI 0x00080000u

/*
 * SPORT RX/TX are slaves of the PCG clock and frame sync, I2S mode, 24-bit
 * words (MSB first), left channel first, data sampled/driven on the I2S edges.
 * DMA runs in chained mode over two TCBs that point at each other.
 * CKRE, L_FIRST and the 24-bit/32-slot framing are bring-up assumptions;
 * VERIFY them against the codec stream on the scope.
 */
#define SPORT_COMMON \
	(OPMODE | CKRE | L_FIRST | SLEN24 | SDEN_A | SCHEN_A)
#define SPORT_RX_CTL (SPORT_COMMON | DTYPE1)
#define SPORT_TX_CTL (SPORT_COMMON | SPTRAN)

#pragma section("cp_dma", ZERO_INIT)
static int rx_buf[2][BLOCK_WORDS];
#pragma section("cp_dma", ZERO_INIT)
static int tx_buf[2][BLOCK_WORDS];

/*
 * TCB layout in memory: { chain pointer, count, modify, index }. The chain
 * pointer register and the chain pointer words hold the address of the last
 * element (index), as in ADI's SPORT chained-DMA examples.
 */
#pragma section("cp_dma", ZERO_INIT)
static unsigned int rx_tcb[2][4];
#pragma section("cp_dma", ZERO_INIT)
static unsigned int tx_tcb[2][4];

#pragma section("cp_dma", ZERO_INIT)
static int left_in[FRAMES];
#pragma section("cp_dma", ZERO_INIT)
static int right_in[FRAMES];
#pragma section("cp_dma", ZERO_INIT)
static int left_out[FRAMES];
#pragma section("cp_dma", ZERO_INIT)
static int right_out[FRAMES];

static unsigned int tcb_pointer(const unsigned int *tcb)
{
	return ((unsigned int)tcb + 3u) & DMA_PTR_MASK;
}

static void build_tcb(unsigned int *tcb, const unsigned int *next,
		const int *buffer, unsigned int flags)
{
	tcb[0] = tcb_pointer(next) | flags;
	tcb[1] = BLOCK_WORDS;
	tcb[2] = 1u;
	tcb[3] = (unsigned int)buffer;
}

void cp100fx_audio_hw_start_clocks(void)
{
	unsigned int phase = CP100FX_PCG_LRCK_PHASE;

	cp100fx_configure_audio_clock_routes();

	*pPCG_SYNC = 0u;
	*pPCG_PW = 0u; /* LRCK is a 50% duty-cycle clock, not a strobe */

	/* Unit A: BICK from CLKIN, LRCK divided from the same CLKIN. */
	*pPCG_CTLA1 = (CP100FX_PCG_BICK_DIV & CLKADIV) | ((phase & 0x3ffu) << 20);
	*pPCG_CTLA0 = (CP100FX_PCG_LRCK_DIV & FSADIV) |
			(((phase >> 10) & 0x3ffu) << 20) | ENFSA | ENCLKA;

#if CP100FX_DRIVE_MCLK
	/* Unit B: MCLK, divisor 1 passes CLKIN through. */
	*pPCG_CTLB1 = CP100FX_PCG_MCLK_DIV & CLKBDIV;
	*pPCG_CTLB0 = ENCLKB;
#endif
}

/* SPORT3 RX DMA block-complete interrupt: process the block that just finished. */
static void audio_dma_isr(uint32_t iid, void *arg)
{
	unsigned int frame;
	unsigned int active = *pIISP3A;
	unsigned int half;
	const int *rx;
	int *tx;

	(void)iid;
	(void)arg;

	/*
	 * The DMA index already points into the next half-buffer. The buffers
	 * are contiguous, so "next" is half 1 for a finished half 0 and
	 * anything else (end of half 1 or start of half 0) for a finished half 1.
	 */
	if (active >= (unsigned int)rx_buf[1] &&
			active < (unsigned int)rx_buf[1] + BLOCK_WORDS)
		half = 0u;
	else
		half = 1u;

	rx = rx_buf[half];
	tx = tx_buf[half];

	for (frame = 0u; frame < FRAMES; ++frame)
	{
		left_in[frame] = cp100fx_sign_extend_24((unsigned int)rx[2u * frame]);
		right_in[frame] = cp100fx_sign_extend_24((unsigned int)rx[2u * frame + 1u]);
	}

	cp100fx_audio_dma_callback(left_in, right_in, left_out, right_out, FRAMES);

	/*
	 * This half is the one the TX DMA has just finished playing, so it is
	 * free; it is sent after the other half, one block from now.
	 */
	for (frame = 0u; frame < FRAMES; ++frame)
	{
		tx[2u * frame] = left_out[frame] & 0x00ffffff;
		tx[2u * frame + 1u] = right_out[frame] & 0x00ffffff;
	}

	++cp100fx_stats.audio_blocks;
}

int cp100fx_audio_hw_start_dma(void)
{
	unsigned int index;

	for (index = 0u; index < BLOCK_WORDS; ++index)
	{
		rx_buf[0][index] = 0;
		rx_buf[1][index] = 0;
		tx_buf[0][index] = 0; /* start with digital silence */
		tx_buf[1][index] = 0;
	}

	build_tcb(rx_tcb[0], rx_tcb[1], rx_buf[0], DMA_PCI);
	build_tcb(rx_tcb[1], rx_tcb[0], rx_buf[1], DMA_PCI);
	build_tcb(tx_tcb[0], tx_tcb[1], tx_buf[0], 0u);
	build_tcb(tx_tcb[1], tx_tcb[0], tx_buf[1], 0u);

	*pSPCTL3 = 0u;
	*pSPCTL0 = 0u;
	*pDIV3 = 0u; /* external clock and frame sync */
	*pDIV0 = 0u;

	*pCPSP3A = tcb_pointer(rx_tcb[0]) | DMA_PCI;
	*pCPSP0A = tcb_pointer(tx_tcb[0]);

	if (adi_int_InstallHandler(ADI_CID_SP3I, audio_dma_isr, 0, true) !=
			ADI_INT_SUCCESS)
		return -1;
	enable_interrupts();

	*pSPCTL3 = SPORT_RX_CTL;
	*pSPCTL0 = SPORT_TX_CTL;
	*pSPCTL3 |= SPEN_A;
	*pSPCTL0 |= SPEN_A;
	return 0;
}
