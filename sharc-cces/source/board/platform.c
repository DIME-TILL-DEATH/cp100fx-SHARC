#include <Cdef21489.h>
#include <def21489.h>

#include "../audio/audio_hw.h"
#include "../config.h"
#include "platform.h"
#include "sru_data_routes.h"

cp100fx_stats_t cp100fx_stats;

int cp100fx_platform_init_safe(void)
{
    cp100fx_configure_ready_output();
    cp100fx_configure_codec_data_routes();
    cp100fx_audio_hw_start_clocks();
    return 0;
}

int cp100fx_platform_start_audio_dma(void)
{
	return cp100fx_audio_hw_start_dma();
}
