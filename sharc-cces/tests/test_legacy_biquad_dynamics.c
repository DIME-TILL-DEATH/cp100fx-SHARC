#include "../source/legacy_modules/legacy_biquad_dynamics.h"
#include <assert.h>
#include <complex.h>
#include <stdio.h>
#include <string.h>
static unsigned checks;
static void check(int ok){ ++checks; assert(ok); }
static double response(legacy_biquad c,double hz){
    double complex z=cexp(-I*6.283185307179586*hz/48000.0);
    return cabs((c.b0+c.b1*z+c.b2*z*z)/(1.0-c.a1*z-c.a2*z*z));
}
static void stable(legacy_biquad c){
    check(fabs(c.a2)<1.0);
    check(1.0-c.a1-c.a2>0.0);
    check(1.0+c.a1-c.a2>0.0);
}
static unsigned bits(float f){unsigned v;memcpy(&v,&f,4);return v;}
int main(void){
    check(bits(1e-25f)==0x15f79688u);
    check(bits(0.007f)==0x3be56042u);
    check(bits(0.00013089970161672682f)==0x3909421fu);
    for(int v=0;v<128;v++){
        legacy_tone_args a[6]; legacy_preamp_tone(v,v,v,a);
        for(int j=0;j<6;j++){
            legacy_biquad c=j==3?legacy_shelf(a[j].gain_db,a[j].hz,a[j].q,1):legacy_peaking(a[j].gain_db,a[j].hz,a[j].q);
            stable(c);
            if(j==3){check(fabs(response(c,24000)/pow(10,a[j].gain_db/20.0)-1)<0.001);check(fabs(response(c,0)-1)<0.001);}
            else {check(fabs(response(c,a[j].hz)/pow(10,a[j].gain_db/20.0)-1)<0.003);float p[5];legacy_peaking_pack_sharc(c,p);check(p[0]==c.b2&&p[1]==c.b1&&p[2]==c.b0&&p[3]==c.a2&&p[4]==c.a1);}
        }
        legacy_biquad c=legacy_peaking(0,120,0.71f); legacy_biquad_state s={0};
        check(fabsf(legacy_biquad_sample(c,&s,0.5f)-0.5f)<1e-6f);
        for(int high=0;high<=1;high++){
            float g=v*48.0f/127.0f-24.0f;
            c=legacy_shelf(g,high?6000:120,0.71f,high);stable(c);
            check(fabs(response(c,high?24000:0)/pow(10,g/20.0)-1)<0.005);
            check(fabs(response(c,high?0:24000)-1)<0.005);
        }
        float x=v*0.01f;check(fabsf(legacy_amp_clip(x)+legacy_amp_clip(-x))<1e-7f);
        check(fabsf(legacy_output_clip(x)+legacy_output_clip(-x))<1e-7f);
        check(fabsf(legacy_output_clip(x))<=0.98f);
    }
    legacy_tone_args a[6];legacy_preamp_tone(63,63,63,a);
    check(fabsf(a[0].gain_db-7)<1e-5f&&a[4].gain_db==0&&fabsf(a[5].gain_db)<1e-5f);
    legacy_preamp_tone(127,127,127,a);check(a[1].hz==366&&a[5].hz==800&&a[4].gain_db==6);
    legacy_compressor_state s; legacy_compressor_reset(&s);
    const float t=-36, slope=0.25f, at=0.9f, rel=0.999f;
    float make=legacy_compressor_makeup(t,32,12);
    check(fabs(make/(0.007*pow(10.0,(12-t+t/32)/20.0))-1)<1e-6);
    double env=1e-25;double max_error=0;
    for(int i=0;i<20000;i++){
        float x=i<10000?0.8f:0.001f;
        double target=fmax(20*log10(fabs(x)+1e-25)-t,0)+1e-25;
        double k=env>=target?rel:at;
        env=target+k*(env-target);
        float y=legacy_compressor_sample(&s,x,t,slope,at,rel,make);
        double want=x*pow(10,(env-1e-25)*(slope-1)/20)*make;
        max_error=fmax(max_error,fabs(y-want));
        check(fabs(y-want)<2e-6);
    }
    check(s.envelope_db<0.002f);
    legacy_compressor_reset(&s);check(legacy_compressor_sample(&s,0,t,slope,at,rel,make)==0);
    printf("PASS: %u checks, compressor max abs error %.9g\n",checks,max_error);
    return 0;
}
