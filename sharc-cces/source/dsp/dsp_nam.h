#ifndef CP100FX_DSP_NAM_H
#define CP100FX_DSP_NAM_H
#include "dsp_chain.h"

enum {
    CP100FX_NAM_OFF = 0, CP100FX_NAM_WARMING = 1,
    CP100FX_NAM_FADING_IN = 2, CP100FX_NAM_ACTIVE = 3,
    CP100FX_NAM_FADING_OUT = 4, CP100FX_NAM_FAULT = 5
};
#define CP100FX_NAM_WARM_BLOCKS 224u
#define CP100FX_NAM_FADE_BLOCKS 4u

extern const cp100fx_dsp_module_t cp100fx_dsp_nam;
/* Status: 0 no model, 1 loading, 2 ready (even while disabled), negative fault.
 * Only request/monitor/input are writable by foreground or debugger.
 * The other diagnostic words are read-only; state is committed by ISR. */
extern volatile int cp100fx_nam_audio_status;
extern volatile unsigned int cp100fx_nam_audio_crc;
extern volatile unsigned int cp100fx_nam_audio_enable_request;
extern volatile unsigned int cp100fx_nam_audio_bypass;
extern volatile unsigned int cp100fx_nam_audio_input_channel;
extern volatile unsigned int cp100fx_nam_audio_state;
extern volatile unsigned int cp100fx_nam_audio_warm_remaining;
extern volatile unsigned int cp100fx_nam_audio_blocks;
extern volatile unsigned int cp100fx_nam_audio_mode1_before;
extern volatile unsigned int cp100fx_nam_audio_mode1_after;
int nam_acquire_model(void);
void nam_publish_model(int valid, unsigned int crc);
#endif
