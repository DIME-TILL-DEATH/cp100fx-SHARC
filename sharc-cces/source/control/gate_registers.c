#include "modules.h"
#include "wire.h"
#include "octets.h"
#include "../dsp/dsp_chain.h"

int gate_write(unsigned int parameter, const volatile unsigned int *data)
{
    unsigned int p;
    switch (parameter) {
    case GATE_ENABLE: p = CP100FX_DSP_PARAM_ENABLE; break;
    case GATE_THRESHOLD_BYTE: p = CP100FX_DSP_PARAM_THRESHOLD; break;
    case GATE_ATTACK_BYTE: p = CP100FX_DSP_PARAM_ATTACK; break;
    case GATE_DECAY_BYTE: p = CP100FX_DSP_PARAM_DECAY; break;
    default: return 0;
    }
    return cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_GATE, p, get16(data));
}
