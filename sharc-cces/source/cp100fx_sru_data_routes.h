#ifndef CP100FX_SRU_DATA_ROUTES_H
#define CP100FX_SRU_DATA_ROUTES_H

void cp100fx_configure_codec_data_routes(void);
void cp100fx_configure_audio_clock_routes(void);
void cp100fx_configure_ready_output(void);
void cp100fx_assert_audio_ready(void);
void cp100fx_ready_falling_edge(void);

#endif
