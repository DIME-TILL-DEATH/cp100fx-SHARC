#include <limits.h>

#include "cp100fx_audio.h"

#define DSP_ADDRESS_MASTER 19u
#define DSP_ADDRESS_MASTER_VOLUME_CONTROL 21u
#define SPI_WORD_MASK 0x0000ffffu
#define PARAMETER_VALUE_MASK 0x000000ffu
#define PARAMETER_DATA_MASK 0x0000ff00u

#if UINT_MAX != 0xffffffffu || INT_MAX != 0x7fffffff
#error "CP100FX audio core requires 32-bit int and unsigned int"
#endif

/*
 * ADSP-21489 is word-addressed. cc21k cannot represent exact 8- or 16-bit
 * C integer types here; transport fields are held in 32-bit words and masked.
 */
static volatile unsigned int master_volume;
static volatile unsigned int expression_volume;

static unsigned int combined_volume(unsigned int master, unsigned int expression)
{
	return (master * expression + (CP100FX_VOLUME_MAX / 2u)) /
			CP100FX_VOLUME_MAX;
}

static int apply_volume(int sample, unsigned int volume)
{
	int scaled;

	if (sample > CP100FX_SAMPLE_MAX)
		sample = CP100FX_SAMPLE_MAX;
	else if (sample < CP100FX_SAMPLE_MIN)
		sample = CP100FX_SAMPLE_MIN;

	/* 24-bit sample * max volume 127 fits in a signed 32-bit int. */
	scaled = sample * (int)volume;
	if (scaled >= 0)
		scaled += (int)(CP100FX_VOLUME_MAX / 2u);
	else
		scaled -= (int)(CP100FX_VOLUME_MAX / 2u);
	scaled /= (int)CP100FX_VOLUME_MAX;

	if (scaled > CP100FX_SAMPLE_MAX)
		return CP100FX_SAMPLE_MAX;
	if (scaled < CP100FX_SAMPLE_MIN)
		return CP100FX_SAMPLE_MIN;
	return scaled;
}

void cp100fx_audio_init(void)
{
	master_volume = 0u;
	expression_volume = CP100FX_VOLUME_MAX;
}

void cp100fx_set_master_volume(unsigned int volume)
{
	if (volume > CP100FX_VOLUME_MAX)
		volume = CP100FX_VOLUME_MAX;
	master_volume = volume;
}

void cp100fx_set_expression_volume(unsigned int volume)
{
	if (volume > CP100FX_VOLUME_MAX)
		volume = CP100FX_VOLUME_MAX;
	expression_volume = volume;
}

unsigned int cp100fx_get_master_volume(void)
{
	return master_volume;
}

unsigned int cp100fx_get_expression_volume(void)
{
	return expression_volume;
}

unsigned int cp100fx_get_effective_volume(void)
{
	return combined_volume(master_volume, expression_volume);
}

int cp100fx_handle_parameter(unsigned int parameter_and_value, unsigned int module)
{
	unsigned int word = parameter_and_value & SPI_WORD_MASK;
	unsigned int parameter = word & PARAMETER_VALUE_MASK;
	unsigned int value = (word & PARAMETER_DATA_MASK) >> 8;
	unsigned int address = module & SPI_WORD_MASK;

	if (value != 0u)
		return 0;

	if (address == DSP_ADDRESS_MASTER)
	{
		cp100fx_set_master_volume(parameter);
		return 1;
	}

	if (address == DSP_ADDRESS_MASTER_VOLUME_CONTROL)
	{
		cp100fx_set_expression_volume(parameter);
		return 1;
	}

	return 0;
}

int cp100fx_sign_extend_24(unsigned int sample)
{
	unsigned int value = sample & 0x00ffffffu;
	return (int)(value ^ 0x00800000u) - 0x00800000;
}

void cp100fx_process_block(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frame_count)
{
	unsigned int master = master_volume;
	unsigned int expression = expression_volume;
	unsigned int volume = combined_volume(master, expression);
	unsigned int frame;

	for (frame = 0u; frame < frame_count; ++frame)
	{
		tx_left[frame] = apply_volume(rx_left[frame], volume);
		tx_right[frame] = apply_volume(rx_right[frame], volume);
	}
}
