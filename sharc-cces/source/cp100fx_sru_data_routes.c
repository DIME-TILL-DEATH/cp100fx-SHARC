#include <def21489.h>
#include <sru.h>

/*
 * Confirmed sheet connections:
 *   AK4621 SDTO -> DAI_P10 -> SPORT3 receive data
 *   SPORT0 transmit data -> DAI_P20 -> AK4621 SDTI
 *
 * This configures only the data-pin routes. It deliberately does not choose
 * BICK/LRCK/MCLK sources, SPORT mode/word length, DMA, or a sample rate.
 */
void cp100fx_configure_codec_data_routes(void)
{
	SRU(LOW, PBEN10_I);
	SRU(DAI_PB10_O, SPORT3_DA_I);

	SRU(SPORT0_DA_O, DAI_PB20_I);
	SRU(HIGH, PBEN20_I);
}

/*
 * DAI_P07 is the SHARC-to-STM32 ready line (STM32 PB9 input).
 * ADI's DAI GPIO configuration uses PBEN=HIGH for output and routes HIGH/LOW
 * to the DAI pin input mux to drive a static level.
 */
void cp100fx_configure_ready_output(void)
{
	SRU(HIGH, PBEN07_I);
	SRU(HIGH, DAI_PB07_I);
}

void cp100fx_ready_falling_edge(void)
{
	SRU(LOW, DAI_PB07_I);
	SRU(HIGH, DAI_PB07_I);
}
