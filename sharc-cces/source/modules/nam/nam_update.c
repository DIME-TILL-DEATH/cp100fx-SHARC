#include "nam_update.h"
#include "pipeline/nam_profile_mode.h"
#if !CP100FX_NAM_PROFILE
#include "nam.h"
#include "pipeline/nam_pipeline_loader.h"

enum activation { WAIT_OFF, INSTALL, WARM };
static enum activation phase;

unsigned int nam_update_capacity(void)
{
    return nam_pipeline_staging() ? NAM_N2P1_WORDS : 0;
}

void nam_update_store(unsigned int word, unsigned int value)
{
    nam_pipeline_staging()[word] = value;
}

void nam_update_check(unsigned int crc) { nam_verify_begin(crc); }
int nam_update_verify(void) { return nam_verify_step(); }

void nam_update_activate(void)
{
    phase = WAIT_OFF;
    cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM, CP100FX_DSP_PARAM_ENABLE, 0u);
}

int nam_update_fault(void)
{
    const cp100fx_nam_context_t *ctx = cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM);
    return !ctx || ctx->status < 0;
}

int nam_update_poll(void)
{
    cp100fx_nam_context_t *ctx = cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM);
    int result;
    if (!ctx) return -1;
    switch (phase) {
    case WAIT_OFF:
        if (!nam_acquire_model(ctx)) return 0;
        phase = INSTALL;
        return 0;
    case INSTALL:
        result = nam_install_step();
        if (!result) return 0;
        nam_publish_model(ctx, result > 0, nam_pipeline_staging()[6]);
        if (result < 0) return -1;
        phase = WARM;
        return 0;
    case WARM:
        if (nam_update_fault()) return -2;
        return ctx->state == CP100FX_NAM_ACTIVE;
    }
    return -1;
}
#endif
