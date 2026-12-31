#include "kernels/reverb_common.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* FIRA API takes causal coefficients; oldest-to-newest legacy table is reversed. */
static void block_oracle(void){
    float x[95]={0},h[64];legacy_time_fir a={0};
    for(unsigned i=0;i<64;i++)h[i]=legacy_time_fir_coeff[63-i];
    for(unsigned b=0;b<17;b++){
        for(unsigned j=0;j<32;j++)x[63+j]=sinf((float)(b*32+j)*.31f);
        for(unsigned j=0;j<32;j++){
            float y=0.f;for(unsigned i=0;i<64;i++)y+=h[63-i]*x[j+i];
            float r=legacy_time_fir_tick(&a,x[63+j]);assert(y==r);
        }
        memmove(x,x+32,63*sizeof(float));
    }
}
int main(void){
    float peak=0;double err=0,power=0;unsigned rng=1;
    for(unsigned i=1;i<32;i++)assert(legacy_time_fir_coeff[i]==legacy_time_fir_coeff[64-i]);
    for(int n=-128;n<=140;n++){
        volatile int value=n;float expected=(float)value/127.f,actual=legacy_rv_k(n);
        assert(!memcmp(&actual,&expected,sizeof expected));
    }
    for(unsigned k=0;k<64;k++){
        legacy_time_fir a={0},b={0},c={0};a.cursor=b.cursor=c.cursor=k;
        for(unsigned i=0;i<2048;i++){
            rng=1664525u*rng+1013904223u;
            float x=i<128?(i==0?1.f:0.f):((int)(rng>>16)-32768)*(1.f/32768.f);
            float ref=legacy_time_fir_tick(&a,x),exact=reverb_fir_tick(&b,x),fold=reverb_fir_folded_tick(&c,x);
            assert(!memcmp(&ref,&exact,sizeof ref));float d=fabsf(ref-fold);
            if(d>peak)peak=d;
            err+=(double)d*d;power+=(double)ref*ref;
        }
    }
    assert(peak<3.e-6f&&sqrt(err/power)<1.e-6);block_oracle();
    printf("FIR exact PASS; folded peak=%g relative_RMS=%g; 32-frame causal window PASS\n",(double)peak,sqrt(err/power));
    return 0;
}
