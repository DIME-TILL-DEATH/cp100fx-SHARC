#include <def21489.h>
#include <sru.h>

#include "cp100fx_config.h"
#include "cp100fx_sru_data_routes.h"

/*
 * Confirmed sheet connections:
 *   AK4621 SDTO -> DAI_P10 -> SPORT3 receive data
 *   SPORT0 transmit data -> DAI_P20 -> AK4621 SDTI
 *
 * This configures only the data-pin routes. The audio clock routes are in
 * cp100fx_configure_audio_clock_routes().
 */
void cp100fx_configure_codec_data_routes(void)
{
	SRU(LOW, PBEN10_I);
	SRU(DAI_PB10_O, SPORT3_DA_I);

	SRU(SPORT0_DA_O, DAI_PB20_I);
	SRU(HIGH, PBEN20_I);
}

/*
 * Audio clocks from the PCG (see cp100fx_config.h):
 *   PCG A clock  -> BICK (DAI_P06 on DEV_BOARD, DAI_P05 on MONO/STEREO)
 *   PCG A sync   -> LRCK, DAI_P09, and the SPORT0/SPORT3 frame syncs
 *   PCG B clock  -> MCLK, DAI_P08 (jumper to MCLKI on DEV_BOARD)
 * Both SPORTs are slaves of these clocks.
 *
 * Each pin's output level is routed before its buffer is enabled, so the pin
 * never briefly drives a stale level.
 */
void cp100fx_configure_audio_clock_routes(void)
{
	SRU(PCG_CLKA_O, SPORT0_CLK_I);
	SRU(PCG_CLKA_O, SPORT3_CLK_I);
	SRU(PCG_FSA_O, SPORT0_FS_I);
	SRU(PCG_FSA_O, SPORT3_FS_I);

#if CP100FX_DRIVE_BICK
#if defined(DEV_BOARD)
	SRU(PCG_CLKA_O, DAI_PB06_I);
	SRU(HIGH, PBEN06_I);
#else
	SRU(PCG_CLKA_O, DAI_PB05_I);
	SRU(HIGH, PBEN05_I);
#endif
#else
#if defined(DEV_BOARD)
	SRU(LOW, PBEN06_I);
	SRU(DAI_PB06_O, SPORT0_CLK_I);
	SRU(DAI_PB06_O, SPORT3_CLK_I);
#else
	SRU(LOW, PBEN05_I);
	SRU(DAI_PB05_O, SPORT0_CLK_I);
	SRU(DAI_PB05_O, SPORT3_CLK_I);
#endif
#endif

#if CP100FX_DRIVE_LRCK
	SRU(PCG_FSA_O, DAI_PB09_I);
	SRU(HIGH, PBEN09_I);
#else
	SRU(LOW, PBEN09_I);
	SRU(DAI_PB09_O, SPORT0_FS_I);
	SRU(DAI_PB09_O, SPORT3_FS_I);
#endif

#if CP100FX_DRIVE_MCLK
	SRU(PCG_CLKB_O, DAI_PB08_I);
	SRU(HIGH, PBEN08_I);
#else
	SRU(LOW, PBEN08_I);
#endif
}

/*
 * DAI_P07 is the SHARC-to-STM32 ready line (STM32 PC15 on DEV_BOARD, PB9 on production variants).
 * ADI's DAI GPIO configuration uses PBEN=HIGH for output and routes HIGH/LOW
 * to the DAI pin input mux to drive a static level. The level is set before
 * the output is enabled so the STM32 does not see a spurious falling edge.
 */
void cp100fx_configure_ready_output(void)
{
	SRU(HIGH, DAI_PB07_I);
	SRU(HIGH, PBEN07_I);
}

#if defined(DEV_BOARD) && CP100FX_STANDALONE_BRINGUP
/* Persistent active-low level, also visible to an MCU that starts later. */
void cp100fx_assert_audio_ready(void)
{
	SRU(LOW, DAI_PB07_I);
}
#endif

/* One active-low pulse: STM32 waits for falling edge on PC15 (DEV_BOARD) or PB9 (production). */
void cp100fx_ready_falling_edge(void)
{
	volatile unsigned int delay;

	SRU(LOW, DAI_PB07_I);
	for (delay = 0u; delay < CP100FX_READY_PULSE_LOOPS; ++delay)
		;
	SRU(HIGH, DAI_PB07_I);
}
