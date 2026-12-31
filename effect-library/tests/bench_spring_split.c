/* Host throughput only; independent module builds. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#if SPRING_TEST_HYBRID
#include "fx_reverb_spring_hybrid.h"
static fx_reverb_spring_hybrid s;
#define F(x) fx_reverb_spring_hybrid_##x
static float ir[2048];
#else
#include "fx_reverb_spring_parametric.h"
static fx_reverb_spring_parametric s;
#define F(x) fx_reverb_spring_parametric_##x
#endif
int main(int argc,char **argv){
    unsigned taps=argc>1?(unsigned)strtoul(argv[1],0,10):1536u;
    F(init)(&s);
#if SPRING_TEST_HYBRID
    if(!taps||taps>2048)return 2;
    for(unsigned i=0;i<taps;i++)ir[i]=.01f/(float)(i+1);
    if(!F(bind_ir)(&s,FX_SPRING_TANK,ir,taps))return 2;
#else
    taps=0;
#endif
    if(!F(set)(&s,FX_SPRING_DECAY,127)||!F(set)(&s,FX_ENABLE,1))return 2;
    float l[32],r[32];unsigned rng=1;double checksum=0;clock_t start=clock();
    const unsigned blocks=30000;
    for(unsigned j=0;j<blocks;j++){
        for(unsigned i=0;i<32;i++){rng=1664525u*rng+1013904223u;l[i]=r[i]=((int)(rng>>16)-32768)*(1.f/32768.f);}
        if(F(process)(&s,(fx_block){l,r,32})!=1)return 1;
        checksum+=l[0];
    }
    printf("hybrid=%d taps=%u state=%zu host_ns/frame=%.2f checksum=%g\n",
           SPRING_TEST_HYBRID,taps,sizeof s,1.e9*(double)(clock()-start)/CLOCKS_PER_SEC/(blocks*32u),checksum);
    return 0;
}
