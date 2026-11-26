#ifndef CP100FX_AUDIO_H
#define CP100FX_AUDIO_H

#define CP100FX_VOLUME_MAX 127u
#define CP100FX_SAMPLE_MIN (-8388608)
#define CP100FX_SAMPLE_MAX 8388607

void cp100fx_audio_init(void);
void cp100fx_set_master_volume(unsigned int volume);
void cp100fx_set_expression_volume(unsigned int volume);
unsigned int cp100fx_get_master_volume(void);
unsigned int cp100fx_get_expression_volume(void);
unsigned int cp100fx_get_effective_volume(void);

/*
 * Decode the two 16-bit words sent by STM32 DSP_SendParameter():
 * first word = parameter_address | (value << 8), second word = module.
 * Returns 1 for the two master-volume module IDs used by the STM32 code.
 */
int cp100fx_handle_parameter(unsigned int parameter_and_value, unsigned int module);

/* Convert a right-aligned 24-bit two's-complement sample to signed Q1.23. */
int cp100fx_sign_extend_24(unsigned int sample);

/*
 * Process a stereo DMA block. Each input/output sample must be right-aligned
 * signed 24-bit Q1.23.
 */
void cp100fx_process_block(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frame_count);

#endif
