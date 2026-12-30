#include <assert.h>

#include "../source/audio/audio.h"

int main(void)
{
	int rx_left[4] = {CP100FX_SAMPLE_MAX, CP100FX_SAMPLE_MIN, 1000000, -1000000};
	int rx_right[4] = {0, 0, CP100FX_SAMPLE_MAX, CP100FX_SAMPLE_MIN};
	int tx_left[4] = {0, 0, 0, 0};
	int tx_right[4] = {0, 0, 0, 0};

	assert(cp100fx_sign_extend_24(0x000000u) == 0);
	assert(cp100fx_sign_extend_24(0x7fffffu) == CP100FX_SAMPLE_MAX);
	assert(cp100fx_sign_extend_24(0x800000u) == CP100FX_SAMPLE_MIN);
	assert(cp100fx_sign_extend_24(0xffffffu) == -1);

	cp100fx_audio_init();
	assert(cp100fx_get_master_volume() == 127u);
	assert(cp100fx_get_expression_volume() == 127u);
	assert(cp100fx_get_effective_volume() == 127u);

	cp100fx_set_expression_volume(127u);
	assert(cp100fx_get_master_volume() == 127u);
	assert(cp100fx_get_expression_volume() == 127u);
	assert(cp100fx_get_effective_volume() == 127u);

	cp100fx_set_master_volume(64u);
	assert(cp100fx_get_master_volume() == 64u);
	assert(cp100fx_get_effective_volume() == 64u);

	cp100fx_set_expression_volume(32u);
	assert(cp100fx_get_master_volume() == 64u);
	assert(cp100fx_get_expression_volume() == 32u);
	assert(cp100fx_get_effective_volume() == 16u);

	/* STM32 sets expression to 127 when expression control is disabled. */
	cp100fx_set_expression_volume(127u);
	assert(cp100fx_get_master_volume() == 64u);
	assert(cp100fx_get_effective_volume() == 64u);

	cp100fx_set_master_volume(127u);
	cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, 4u);
	assert(tx_left[0] == CP100FX_SAMPLE_MAX);
	assert(tx_left[1] == CP100FX_SAMPLE_MIN);
	assert(tx_left[2] == 1000000);
	assert(tx_left[3] == -1000000);
	assert(tx_right[2] == CP100FX_SAMPLE_MAX);
	assert(tx_right[3] == CP100FX_SAMPLE_MIN);

	cp100fx_set_master_volume(64u);
	cp100fx_set_expression_volume(127u);
	rx_left[0] = 127;
	rx_left[1] = -127;
	cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, 2u);
	assert(tx_left[0] == 64);
	assert(tx_left[1] == -64);

	cp100fx_process_mono_block(rx_left, tx_left, tx_right, 2u);
	assert(tx_left[0] == 64 && tx_right[0] == 64);
	assert(tx_left[1] == -64 && tx_right[1] == -64);

	cp100fx_set_master_volume(0u);
	rx_left[0] = CP100FX_SAMPLE_MAX;
	rx_right[0] = CP100FX_SAMPLE_MIN;
	cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, 1u);
	assert(tx_left[0] == 0);
	assert(tx_right[0] == 0);

	cp100fx_set_master_volume(200u);
	assert(cp100fx_get_master_volume() == 127u);

	return 0;
}
