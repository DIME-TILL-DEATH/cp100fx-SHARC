#include "../source/legacy_modules/legacy_modulation_er.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned checks;
static void check(int ok){ ++checks; assert(ok); }
static void near(float a,float b){check(fabsf(a-b)<2e-6f);}
int main(void)
{
    static legacy_er_state er;
    for(unsigned v=0;v<128;v++) {
        legacy_er_set_size(&er,v);
        for(unsigned i=0;i<30;i++) check(er.taps[i]<16384);
    }
    legacy_er_set_scale(&er,1);
    for(unsigned i=0;i<30;i++) check(er.taps[i]==legacy_er_base_taps[i]);
    for(unsigned i=0;i<16384;i++) er.ring[i]=(float)(sin(i*1.738+1)*0.25);
    er.cursor=173;
    legacy_er_pair y=legacy_er_core(&er,0.12f);
    /* Actual restricted VISA interpretation, seed=1, scale=1. */
    near(y.a,-0.44038647413253784f); near(y.b,-0.09450866281986237f);
    const unsigned offsets[]={16137,16241,16321,2,16377,16371,16374};
    const float expected[]={-0.03893398493528366f,0.03652837872505188f,
        0.12292954325675964f,0.27912598848342896f,-0.06284084144148695f,
        -0.1464112102985382f,-0.03142042085528374f};
    for(unsigned i=0;i<7;i++) near(er.ring[(173+offsets[i])&16383u],expected[i]);
    check(er.cursor==172);
    memset(&er,0,sizeof er);legacy_er_set_scale(&er,1);
    y=legacy_er_tick(&er,1,1,1);near(y.a,0);near(y.b,0);check(er.cursor==16383);near(er.ramp,0.001f);
    legacy_first_order_coeff identity={1,0,0};
    static legacy_flanger_state fl;
    fl.ramp=1;fl.ring[10]=0.2f;fl.ring[11]=0.6f;
    near(legacy_flanger_tick(&fl,0.5f,identity,0.25f,1,10,0,0,1,0,0,1),0.4f);
    check(fl.cursor==2047);near(fl.ring[0],0.5f);
    near(legacy_flanger_tick(&fl,0.5f,identity,0,0,0,0.5f,0,1,0,0,1),0.7f);
    check(fl.cursor==2046);
    static legacy_phaser_state ph;
    for(unsigned v=0;v<5;v++) {
        memset(&ph,0,sizeof ph);ph.ramp=1;
        unsigned n=legacy_phaser_stages(v);check(n==v+4);
        for(unsigned i=0;i<=n;i++) near(legacy_phaser_tick(&ph,i==0?1:0,identity,0,0,0,n,0,0,1,1),i==n?1:0);
    }
    near(legacy_phaser_coefficient(0.5f,1,0),0);
    near(legacy_phaser_coefficient(0,0,1),0.99f);
    near(legacy_mod_phase(0.75f,0.25f),1);near(legacy_mod_phase(1,0.1f),0);
    check(legacy_mod_ramp(0.999f,1,0.01f,0.01f)>1);
    near(legacy_mod_ramp(0.005f,0,0.01f,0.01f),0);
    printf("PASS: %u checks, ER restricted-VISA fixture and FL/PH host core\n",checks);
    return 0;
}
