#include <limits.h>

#include "audio.h"

#if UINT_MAX != 0xffffffffu || INT_MAX != 0x7fffffff
#error "CP100FX audio core requires 32-bit int and unsigned int"
#endif

/* Foreground publishes both controls with a single aligned word store. */
static volatile unsigned int volumes;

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

void cp100fx_set_volumes(unsigned int master, unsigned int expression)
{
    if (master > CP100FX_VOLUME_MAX) master = CP100FX_VOLUME_MAX;
    if (expression > CP100FX_VOLUME_MAX) expression = CP100FX_VOLUME_MAX;
    volumes = master | (expression << 8);
}

void cp100fx_audio_init(void)
{
    cp100fx_set_volumes(CP100FX_VOLUME_MAX, CP100FX_VOLUME_MAX);
}

void cp100fx_set_master_volume(unsigned int volume)
{
    cp100fx_set_volumes(volume, cp100fx_get_expression_volume());
}

void cp100fx_set_expression_volume(unsigned int volume)
{
    cp100fx_set_volumes(cp100fx_get_master_volume(), volume);
}

unsigned int cp100fx_get_master_volume(void) { return volumes & 255u; }
unsigned int cp100fx_get_expression_volume(void) { return volumes >> 8; }

unsigned int cp100fx_get_effective_volume(void)
{
    unsigned int pair = volumes;
    return combined_volume(pair & 255u, pair >> 8);
}

int cp100fx_sign_extend_24(unsigned int sample)
{
	unsigned int value = sample & 0x00ffffffu;
	return (int)(value ^ 0x00800000u) - 0x00800000;
}

void cp100fx_process_block(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frame_count)
{
	unsigned int volume = cp100fx_get_effective_volume();
	unsigned int frame;

	for (frame = 0u; frame < frame_count; ++frame)
	{
		tx_left[frame] = apply_volume(rx_left[frame], volume);
		tx_right[frame] = apply_volume(rx_right[frame], volume);
	}
}

void cp100fx_process_mono_block(const int *rx_left, int *tx_left, int *tx_right,
        unsigned int frame_count)
{
    const unsigned int volume = cp100fx_get_effective_volume();
    unsigned int frame;

    for (frame = 0u; frame < frame_count; ++frame) {
        const int sample = apply_volume(rx_left[frame], volume);
        tx_left[frame] = tx_right[frame] = sample;
    }
}
