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

void cp100fx_set_volumes(unsigned int master, unsigned int expression);

/* Convert a right-aligned 24-bit two's-complement sample to signed Q1.23. */
int cp100fx_sign_extend_24(unsigned int sample);

/*
 * Process a stereo DMA block. Each input/output sample must be right-aligned
 * signed 24-bit Q1.23.
 */
/* One mono gain calculation, duplicate to the two DAC planes. */
void cp100fx_process_mono_block(const int *rx_left, int *tx_left, int *tx_right,
        unsigned int frame_count);
void cp100fx_process_block(const int *rx_left, const int *rx_right,
		int *tx_left, int *tx_right, unsigned int frame_count);

#endif
