#include "legacy_remaining_controls.h"
#include <assert.h>
#include <stdio.h>

static unsigned checks;
static void check(float actual, double expected)
{
    assert(fabs((double)actual-expected) <= 3e-6*fmax(1e-4,fabs(expected)));
    ++checks;
}
int main(void)
{
    for (unsigned v=0; v<128; ++v) {
        double n=(double)v/127.0, s=pow(n,2), r=pow(1-n,2);
        legacy_crossfade_t g=legacy_mod_mix((uint8_t)v);
        check(g.dry, fmin(1.0,(127.0-v)/64.0));
        check(g.wet, fmin(1.0,v/63.0));
        check(legacy_ctrl_volume(v),s);
        check(legacy_flanger_step(v),0.0002*s);
        check(legacy_flanger_width(v),1023*s);
        check(legacy_flanger_feedback(v),0.9*n);
        check(legacy_mod_hpf_argument(v),20+980*n);
        check(legacy_phaser_step(v),0.0001*s);
        check(legacy_phaser_center(v),0.99*pow(1-n,0.1));
        check(legacy_phaser_width(v),n);
        check(legacy_phaser_feedback(v),0.9*sqrt(n));
        check(legacy_eq_lpf_argument(v),1000+19000*r);
        check(legacy_reverb_wet(v),0.1*fmin(1.0,pow(v/63.0,2)));
        check(legacy_reverb_time_control(v),sqrt(n));
        check(legacy_reverb_diffusion(v),0.7*(1-n));
        assert(legacy_reverb_predelay_control(v)==129*v); ++checks;
        check(legacy_early_wet(v),fmin(1.0,pow(v/63.0,2)));
        check(legacy_amp_master(v),0.23287685215473175+3*s);
        check(legacy_amp_level(v),0.2+0.8*n);
        check(legacy_amp_master_compensation(v),0.3+0.7*r);
        check(legacy_preamp_gain(v),1+5*n);
        check(legacy_gate_threshold_argument(v),-87+70*n);
        assert(legacy_gate_attack_control(v)==10*v+1); ++checks;
        assert(legacy_gate_decay_control(v)==10*v+10); ++checks;
        check(legacy_comp_threshold_argument(v),-24-36*sqrt(n));
        check(legacy_rf_step(v),0.000001+0.0003*s);
        check(legacy_rf_lpf_control(v),0.0005+0.02*n);
        check(legacy_rf_hpf_control(v),0.02+0.24*n);
        check(legacy_rf_resonance_control(v),0.1+0.8*n);
        check(legacy_rf_threshold_control(v),0.1+8*n);
        check(legacy_rf_volume_control(v),0.5+2*n);
        check(legacy_rf_ext_control(v),0.5*n);
    }
    /* Test the signed domain only where the nominal EQ quantities are valid. */
    const int base[5]={120,360,800,2000,6000}, step[5]={1,1,2,10,50};
    for (unsigned b=0;b<5;++b)
        for (int v=-60;v<=60;++v) {
            assert(legacy_eq_frequency(b,(int8_t)v)==base[b]+step[b]*v); ++checks;
        }
    for (int v=-60;v<=100;++v)
        check(legacy_eq_q((int8_t)v),v<=30?0.7+0.01*v:0.1*(v-20));
    printf("PASS: %u algebraic checks\n",checks);
    return 0;
}
