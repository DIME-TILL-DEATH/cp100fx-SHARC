/* Host comparative throughput only, not a SHARC cycle measurement. */
#include "fx_reverb_classic.h"
#include "fx_reverb_spatial.h"
#include "fx_reverb_nonlinear.h"
#include "fx_reverb_legacy_spring.h"
#include "reference/oracle_reverb.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <math.h>
#define B 32u
#define BLOCKS 4096u
#define REPEATS 3u
static fx_reverb_classic classic;
static float classic_mem[2u*fx_reverb_classic_voice_words];
static fx_reverb_spatial spatial;
static float spatial_mem[2u*fx_reverb_spatial_voice_words];
static fx_reverb_nonlinear nonlinear;
static float nonlinear_mem[2u*fx_reverb_nonlinear_voice_words];
static fx_reverb_legacy_spring spring;
static float spring_mem[2u*fx_reverb_legacy_spring_voice_words];
static oracle_reverb oracle;
static volatile float sink;
static float in_l[B],in_r[B];
static void init(unsigned mode,int old){
    if(old)oracle_reverb_init(&oracle);
    else if(mode==0){int ok=fx_reverb_classic_init(&classic,classic_mem,classic_mem+fx_reverb_classic_voice_words,fx_reverb_classic_voice_words);assert(ok);}
    else if(mode==4){int ok=fx_reverb_legacy_spring_init(&spring,spring_mem,spring_mem+fx_reverb_legacy_spring_voice_words,fx_reverb_legacy_spring_voice_words);assert(ok);}
    else if(mode<4){int ok=fx_reverb_spatial_init(&spatial,spatial_mem,spatial_mem+fx_reverb_spatial_voice_words,fx_reverb_spatial_voice_words);assert(ok);}
    else {int ok=fx_reverb_nonlinear_init(&nonlinear,nonlinear_mem,nonlinear_mem+fx_reverb_nonlinear_voice_words,fx_reverb_nonlinear_voice_words);assert(ok);}
}
static int set(unsigned mode,int old,unsigned p,unsigned v){
    if(old)return oracle_reverb_set(&oracle,p,v);
    if(mode==0)return fx_reverb_classic_set(&classic,p,v);
    if(mode==4)return fx_reverb_legacy_spring_set(&spring,p,v);
    if(mode<4)return fx_reverb_spatial_set(&spatial,p,v);
    return fx_reverb_nonlinear_set(&nonlinear,p,v);
}
static int process(unsigned mode,int old,fx_block b){
    if(old)return oracle_reverb_process(&oracle,b);
    if(mode==0)return fx_reverb_classic_process(&classic,b);
    if(mode==4)return fx_reverb_legacy_spring_process(&spring,b);
    if(mode<4)return fx_reverb_spatial_process(&spatial,b);
    return fx_reverb_nonlinear_process(&nonlinear,b);
}
static unsigned retiring(unsigned mode,int old){
    if(old)return oracle.retiring;
    if(mode==0)return classic.retiring;
    if(mode==4)return spring.retiring;
    if(mode<4)return spatial.retiring;
    return nonlinear.retiring;
}
static void blocks(unsigned mode,int old,unsigned n){
    float l[B],r[B];
    for(unsigned j=0;j<n;j++){
        for(unsigned i=0;i<B;i++){l[i]=in_l[i];r[i]=in_r[i];}
        assert(process(mode,old,(fx_block){l,r,B})==1);
        sink+=l[j%B]+r[j%B];
    }
}
static double run(unsigned mode,int old,int dual){
    double best=1e30;
    for(unsigned k=0;k<REPEATS;k++){
        init(mode,old);assert(set(mode,old,1,mode));assert(set(mode,old,0,96));
        assert(set(mode,old,3,55));assert(set(mode,old,2,70));
        assert(set(mode,old,FX_ENABLE,1));blocks(mode,old,512);
        if(dual){assert(set(mode,old,9,17));assert(retiring(mode,old)!=2u);blocks(mode,old,8);}
        clock_t t=clock();blocks(mode,old,BLOCKS);clock_t dt=clock()-t;
        if(dual)assert(retiring(mode,old)!=2u);
        double ns=(double)dt*1e9/((double)CLOCKS_PER_SEC*BLOCKS*B);
        if(ns<best)best=ns;
    }
    return best;
}
int main(void){
    for(unsigned i=0;i<B;i++){in_l[i]=.15f*sinf(i*.27f);in_r[i]=.11f*cosf(i*.23f);}
    puts("mode,oracle_ns_frame,split_ns_frame,split_two_voices_ns_frame");
    for(unsigned m=0;m<7;m++){
        double a=run(m,1,0),b=run(m,0,0),c=run(m,0,1);
        printf("%u,%.2f,%.2f,%.2f\n",m,a,b,c);
    }
    return !isfinite(sink);
}
