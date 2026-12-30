#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../source/modules/gate/gate.h"
#include "../source/config.h"
#include "../../effect-library/fx_noise_gate.h"

static float l[32], r[32], a[32], b[32];
static cp100fx_dsp_block_t block = {l, 0, 32};
static cp100fx_gate_context_t instance;
static void set(unsigned int p, unsigned int v)
{ assert(cp100fx_gate.set_parameter(&instance,p,v)); }

int main(void)
{
    unsigned int i, n;
    fx_noise_gate oracle;
    cp100fx_gate_context_t independent;
    assert(cp100fx_gate.init(&instance));
    assert(cp100fx_gate.init(&independent));
    assert(!cp100fx_gate.needs_process(&instance));
    assert(!cp100fx_gate.set_parameter(&instance,CP100FX_DSP_PARAM_THRESHOLD,128));
    assert(!cp100fx_gate.set_parameter(&instance,CP100FX_DSP_PARAM_ENABLE,2));
    fx_noise_gate_init(&oracle);
    /* Reference library is nominal 48 kHz; match its time constants to
     * the selected board while keeping its detector and fade algorithm. */
    oracle.attack *= 48000.f / CP100FX_AUDIO_SAMPLE_RATE_HZ;
    oracle.decay *= 48000.f / CP100FX_AUDIO_SAMPLE_RATE_HZ;
    oracle.release = expf(-100.f / CP100FX_AUDIO_SAMPLE_RATE_HZ);
    assert(fx_noise_gate_set(&oracle,FX_ENABLE,1));
    set(CP100FX_DSP_PARAM_ENABLE,1);
    assert(!cp100fx_gate.needs_process(&independent));
    for(n=0;n<1000;++n) {
        for(i=0;i<32;++i) {
            a[i] = (n<10 || (n>=800 && n<810)) ? .2f : .00001f;
            b[i] = a[i] * -.5f;
            l[i] = a[i]; r[i] = b[i];
        }
        cp100fx_gate.sidechain(&instance,l,r,32);
        cp100fx_gate.process(&instance,&block);
        fx_noise_gate_process(&oracle,(fx_block){a,b,32});
        for(i=0;i<32;++i) {
            assert(fabsf(l[i]-a[i])<2e-6f);
            assert(r[i] == ((n<10 || (n>=800 && n<810)) ? .2f : .00001f) * -.5f); /* R not processed */
        }
    }
    /* Raw input silent but processed path loud: must remain closed. */
    assert(cp100fx_gate.reset(&instance));
    for(n=0;n<4;++n) {
        for(i=0;i<32;++i) { l[i]=0.f; r[i]=1.f; }
        cp100fx_gate.sidechain(&instance,l,r,32);
        for(i=0;i<32;++i) { l[i]=.75f; r[i]=.25f; }
        assert(cp100fx_gate.process(&instance,&block)==1);
    }
    assert(l[31]==0.f && r[31]==.25f);
    set(CP100FX_DSP_PARAM_ENABLE,0);
    for(n=0;n<4;++n) {
        assert(cp100fx_gate.needs_process(&instance));
        for(i=0;i<32;++i) l[i]=r[i]=0.f;
        cp100fx_gate.sidechain(&instance,l,r,32);
        for(i=0;i<32;++i) l[i]=r[i]=.75f;
        cp100fx_gate.process(&instance,&block);
    }
    assert(!cp100fx_gate.needs_process(&instance) && l[31]==.75f && r[31]==.75f);
    assert(!cp100fx_gate.needs_process(&independent) && independent.envelope == 0.f);
    puts("Gate mono library parity, raw L sidechain (R ignored), context isolation and bypass PASS");
    return 0;
}
