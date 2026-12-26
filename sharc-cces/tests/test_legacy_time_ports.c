#include "legacy_time_ports.h"
#include <string.h>
#include <assert.h>
#include <stdio.h>

static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static legacy_delay_port dl;
static legacy_rv_port rv;
static float sine[LEGACY_DELAY_SINE_WORDS];
static void fir_test(void)
{
    uint32_t h=2166136261u;
    for(unsigned i=0;i<64;i++){uint32_t w;memcpy(&w,&legacy_time_fir_coeff[i],4);h=(h^w)*16777619u;}
    CHECK(h==0xd11099b9u);
    legacy_time_fir s={0};
    for(unsigned i=0;i<64;i++)CHECK(legacy_time_fir_tick(&s,i==0?1.0f:0.0f)==legacy_time_fir_coeff[63-i]);
    CHECK(s.cursor==0);CHECK(legacy_time_fir_tick(&s,0)==0);
}
static void return_test(void)
{
    legacy_time_return s={0};
    s.hp=legacy_first_order(200,1);s.lp=legacy_first_order(2000,0);
    legacy_first_order_state hp={0},lp={0};float history[64]={0};
    for(unsigned i=0;i<130;i++){
        /* Hold successive pairs of samples, no zero stuffing. */
        float x=(i/2u)%3u==0?0.25f:-0.125f;
        float v=legacy_first_order_tick(&lp,s.lp,legacy_first_order_tick(&hp,s.hp,x));
        memmove(history,history+1,63*sizeof(float));history[63]=v;
        float expected=0;for(unsigned j=0;j<64;j++)expected+=history[j]*legacy_time_fir_coeff[j];
        legacy_rv_pair y=legacy_time_return_tick(&s,(legacy_rv_pair){x,0});
        CHECK(y.a==expected);CHECK(y.b==0);
    }
}
static void delay_test(void)
{
    legacy_delay_make_sine(sine);
    const uint8_t values[14]={96,64,32,31,63,64,64,32,0,45,0,0,10,0};
    for(unsigned i=0;i<14;i++)CHECK(legacy_delay_port_set(&dl,i,values[i]));
    CHECK(dl.controls.period==240);CHECK(dl.controls.second_offset==legacy_delay_offset_ticks(240,32));
    CHECK(dl.runtime.wet==1);CHECK(dl.controls.hp_enabled&&dl.controls.lp_enabled);
    CHECK(dl.controls.hp.b0!=dl.ret.hp.b0);CHECK(dl.controls.lp.b0!=dl.ret.lp.b0);
    CHECK(legacy_delay_port_set(&dl,2,0));CHECK(!dl.controls.lp_enabled&&dl.ret.lp.b0>0);
    CHECK(legacy_delay_port_set(&dl,3,0));CHECK(!dl.controls.hp_enabled&&dl.ret.hp.b0>0);
    CHECK(!legacy_delay_port_set(&dl,14,0));CHECK(!legacy_delay_port_set(&dl,10,2));
    CHECK(!legacy_delay_port_set(&dl,0,128));CHECK(!legacy_delay_port_set(&dl,12,10));
    dl.enabled=1;dl.controls.input_gain=1;dl.runtime.tail=1;
    CHECK(legacy_delay_port_dry(&dl)==legacy_rv_dry(96));
    legacy_time_capture(&dl.io,0,(legacy_rv_pair){.5f,.75f});
    legacy_time_capture(&dl.io,1,(legacy_rv_pair){.125f,.25f});
    CHECK(dl.io.send.a==.5f&&dl.io.send.b==.75f);
    legacy_delay_port_foreground(&dl,sine);
    CHECK(dl.dsp.ring[0]==.5f);
    legacy_rv_pair old=dl.io.published;
    CHECK(legacy_delay_port_set(&dl,11,0));
    legacy_delay_port_foreground(&dl,sine);
    CHECK(dl.dsp.forward==1);CHECK(dl.io.published.a==old.a&&dl.io.published.b==old.b);
    CHECK(legacy_delay_port_set(&dl,12,5));CHECK(dl.controls.period==120);
    for(unsigned i=0;i<512;i++){
        legacy_rv_pair x={i==0?1.0f:0.0f,0};
        legacy_time_capture(&dl.io,i&1u,x);
        if(!(i&1u))legacy_delay_port_foreground(&dl,sine);
        legacy_rv_pair y=legacy_delay_port_return48(&dl);
        CHECK(isfinite(y.a)&&isfinite(y.b));
    }
}
static void reverb_test(void)
{
    CHECK(legacy_rv_port_set(&rv,2,32));CHECK(legacy_rv_port_set(&rv,3,0));
    const uint8_t values[13]={64,0,32,0,64,32,31,25,40,0,0,0,0};
    for(unsigned i=0;i<13;i++)CHECK(legacy_rv_port_set(&rv,i,values[i]));
    CHECK(!legacy_rv_port_set(&rv,1,7));CHECK(!legacy_rv_port_set(&rv,13,0));
    CHECK(legacy_rvd_valid(&rv.runtime.dc));
    rv.enabled=1;rv.runtime.fade.input=1;rv.runtime.fade.tail=1;rv.runtime.fade.wet=1;
    rv.runtime.fade.wet_step=.0005f;
    legacy_rv_port_capture(&rv,0,(legacy_rv_pair){.5f,.25f},(legacy_rv_pair){.125f,.25f});
    legacy_rv_port_capture(&rv,1,(legacy_rv_pair){0,0},(legacy_rv_pair){0,0});
    CHECK(rv.io.send.a==.875f&&rv.io.send.b==.625f);
    legacy_rv_port_foreground(&rv);
    CHECK(rv.runtime.pre.ring[0]==1.75f);
    CHECK(legacy_rv_port_dry(&rv)==legacy_rv_dry(64));
    for(unsigned type=0;type<=6;type++){
        CHECK(legacy_rv_port_set(&rv,1,type));
        for(unsigned i=0;i<512;i++){
            legacy_rv_port_capture(&rv,i&1u,(legacy_rv_pair){i==0?.5f:0.0f,0},(legacy_rv_pair){0,0});
            if(!(i&1u))legacy_rv_port_foreground(&rv);
            legacy_rv_pair y=legacy_rv_port_return48(&rv);
            CHECK(isfinite(y.a)&&isfinite(y.b));
        }
    }
    CHECK(legacy_rv_port_set(&rv,9,127));CHECK(rv.runtime.delay==16383);
    CHECK(legacy_rv_port_set(&rv,10,1));CHECK(rv.tail_off);
    CHECK(legacy_rv_port_set(&rv,11,1));CHECK(legacy_rv_port_set(&rv,12,1));
    CHECK(rv.flag11&&rv.flag12);
    legacy_rv_pair y=legacy_time_rv_mix((legacy_rv_pair){2,4},(legacy_rv_pair){.5f,.25f},(legacy_rv_pair){1,2},.25f,.5f);
    CHECK(y.a==1.5f&&y.b==2.25f);
    rv.enabled=0;CHECK(legacy_rv_port_dry(&rv)==1);
}
static legacy_er_port er;
static void er_test(void)
{
    CHECK(legacy_er_port_set(&er,0,63));CHECK(legacy_er_port_set(&er,1,32));
    CHECK(!legacy_er_port_set(&er,2,0));CHECK(!legacy_er_port_set(&er,0,128));
    CHECK(er.wet==1);
    legacy_er_port_capture(&er,0,(legacy_rv_pair){.5f,.25f},(legacy_rv_pair){.125f,.25f});
    legacy_er_port_capture(&er,1,(legacy_rv_pair){0,0},(legacy_rv_pair){0,0});
    CHECK(er.io.send.a==.875f&&er.io.send.b==.625f);
    er.enabled=1;er.dsp.ramp=1;
    legacy_er_port_foreground(&er);CHECK(er.dsp.cursor==16383);
    unsigned old=er.dsp.cursor;float ramp=er.dsp.ramp;
    er.enabled=0;legacy_er_port_foreground(&er);
    CHECK(er.dsp.cursor==old&&er.dsp.ramp==ramp);
    CHECK(er.io.published.a==0&&er.io.published.b==0);
    er.io.published=(legacy_rv_pair){1,0};
    legacy_rv_pair out=legacy_er_port_return48(&er);
    CHECK(out.a==legacy_time_fir_coeff[63]&&out.b==0);
    er.io.published=(legacy_rv_pair){0,0};
    out=legacy_er_port_return48(&er);
    CHECK(out.a==legacy_time_fir_coeff[62]&&out.b==0);
    out=legacy_er_port_mix(&er,(legacy_rv_pair){2,4},(legacy_rv_pair){.5f,.25f});
    CHECK(out.a==2.5f&&out.b==4.25f);
    er.enabled=1;CHECK(legacy_er_port_set(&er,0,127));
    out=legacy_er_port_mix(&er,(legacy_rv_pair){2,4},(legacy_rv_pair){.5f,.25f});
    CHECK(out.a==.5f&&out.b==.25f);
    CHECK(legacy_time_rv_ramp_tick(.5f,0)==.5f);
    CHECK(legacy_time_rv_ramp_tick(.5f,1)==.5f+.0001f);
    CHECK(legacy_time_rv_ramp_tick(1,1)==1);
    for(unsigned i=0;i<512;i++){
        legacy_er_port_capture(&er,i&1u,(legacy_rv_pair){i==0?.5f:0.0f,0},(legacy_rv_pair){0,0});
        if(!(i&1u))legacy_er_port_foreground(&er);
        out=legacy_er_port_return48(&er);CHECK(isfinite(out.a)&&isfinite(out.b));
    }
}
int main(void)
{
    fir_test();return_test();delay_test();reverb_test();er_test();
    printf("legacy_time_ports PASS %u\n",checks);return 0;
}
