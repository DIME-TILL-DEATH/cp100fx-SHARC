#include "legacy_time_runtime.h"
#include <assert.h>
#include <stdio.h>
static legacy_rv_runtime rv;
static legacy_delay_state dl;
static float sine[65536];
static unsigned checks;
static void check(int ok){++checks;assert(ok);}
static void near(float a,float b){check(fabsf(a-b)<2e-6f);}
int main(void)
{
    legacy_rvd_controls c={0};legacy_rvd_lengths(&c,1);
    unsigned lengths[]={558,594,639,678,711,746,779,809,558,606,650,690,723,757,790,820,113,171,221,278,113,182,232,290};
    for(unsigned i=0;i<16;i++)check(c.comb_len[i]==lengths[i]);
    for(unsigned i=0;i<8;i++)check(c.ap_len[i]==lengths[i+16]);
    for(unsigned v=0;v<128;v++){
        legacy_rvd_lengths(&c,legacy_rvd_scale(legacy_rvd_size_word(v)));check(legacy_rvd_valid(&c));
        legacy_rvd_gains(&c,v);for(unsigned i=0;i<16;i++)check(c.gain[i]>=-1&&c.gain[i]<=0);
        check(legacy_rvd_damping(v)>=0&&legacy_rvd_damping(v)<1);
        check(legacy_delay_offset_ticks(65520,v)<=(unsigned)65520);
    }
    near(legacy_rvd_decay_seconds(0),.03f);near(legacy_rvd_decay_seconds(127),59.03f);
    float a=.005f,t=.005f;check(legacy_time_normal_fade(&a,&t,0,1));near(a,0);near(t,0);
    a=.01f;t=.01f;check(!legacy_time_normal_fade(&a,&t,0,1));near(a,0);near(t,0);
    a=.005f;t=.5f;check(!legacy_time_normal_fade(&a,&t,0,0));near(a,0);near(t,.5f);
    legacy_rv_fades f={.5f,.5f,.00025f,.0005f,0};check(legacy_rv_fade_tick(&f,0,1,1,1,1));near(f.wet,0);check(f.latch==1);
    check(!legacy_rv_fade_tick(&f,0,1,1,1,1));near(f.wet,.01f);near(f.input,.51f);
    legacy_delay_make_sine(sine);near(sine[0],.5f);near(sine[65535],.5f);
    legacy_delay_runtime r={0};legacy_delay_controls d={0};r.step=.00001f;r.wet=r.tail=1;d.input_gain=1;d.pan1_a=d.pan1_b=1;
    legacy_delay_offset_set(&r,&d,127);legacy_delay_time_high(&r,&d,0);check(legacy_delay_time_low(&r,&dl,&d,10));check(d.period==240&&d.second_offset==240);
    legacy_delay_runtime_tick(&r,&dl,&d,sine,.5f,1,0);check(dl.forward==1);
    legacy_delay_time_high(&r,&d,1);float phase=r.phase;legacy_delay_runtime_tick(&r,&dl,&d,sine,0,1,0);check(dl.forward==1&&r.phase>phase);
    d.reverse_mode=1;check(legacy_delay_time_low(&r,&dl,&d,0));check(d.period==6144&&dl.reverse==0&&dl.ring[0]==0);
    rv.time_wire=64;rv.fade=(legacy_rv_fades){1,1,1,.0005f,0};rv.wet_gain=.1f;
    legacy_rv_runtime_detune(&rv,64);legacy_rv_runtime_diffusion(&rv,64);legacy_rv_runtime_damping(&rv,64);
    check(legacy_rv_runtime_size(&rv,0));check(legacy_rvd_valid(&rv.dc));
    for(unsigned type=0;type<=6;type++){
        check(legacy_rv_runtime_type(&rv,type));double energy=0;
        for(unsigned i=0;i<65536;i++){legacy_rv_pair y=legacy_rv_runtime_tick(&rv,i==0?.12f:0,1,0,0,0,0);check(isfinite(y.a)&&isfinite(y.b));energy+=(double)y.a*y.a+(double)y.b*y.b;}
        check(energy>0&&energy<100);printf("type%u energy %.8g\n",type,energy);
    }
    printf("PASS %u checks, time-effect controls and combined half-rate runtime\n",checks);return 0;
}
