/* Real measured IR regression. Checks stay enabled in Release builds.
 * No board, timing driver or firmware dependencies. */
#include "experiments/spring/ir/prepared/test_banks.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#define REQUIRE(c) do { if(!(c)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);return 1;} } while(0)
static fx_reverb_spring_hybrid a,b;
static int prepare(fx_reverb_spring_hybrid *s,unsigned type)
{
    return fx_reverb_spring_hybrid_set(s,FX_TYPE,type)
        &&fx_reverb_spring_hybrid_set(s,FX_SPRING_MIX,32)
        &&fx_reverb_spring_hybrid_set(s,FX_SPRING_DWELL,64)
        &&fx_reverb_spring_hybrid_set(s,FX_SPRING_DRIP,16)
        &&fx_reverb_spring_hybrid_set(s,FX_SPRING_DECAY,127)
        &&fx_reverb_spring_hybrid_set(s,FX_ENABLE,1);
}
int main(void)
{
    fx_reverb_spring_hybrid_init(&a);fx_reverb_spring_hybrid_init(&b);
    REQUIRE(!fx_reverb_spring_hybrid_set(&a,FX_ENABLE,1));
    REQUIRE(spring_test_bind_banks(&a)&&spring_test_bind_banks(&b));
    REQUIRE(!fx_reverb_spring_hybrid_set(&a,FX_TYPE,FX_SPRING_AMP));
    REQUIRE(!fx_reverb_spring_hybrid_set(&a,FX_TYPE,FX_SPRING_PEDAL));
    const unsigned types[]={FX_SPRING_TANK,FX_SPRING_ECHO};
    for(unsigned k=0;k<2;k++){
        REQUIRE(prepare(&a,types[k])&&prepare(&b,types[k]));
        REQUIRE(!fx_reverb_spring_hybrid_set(&a,FX_TYPE,types[k^1u]));
        REQUIRE(!spring_test_bind_banks(&a));
        unsigned rng=123;double wet_energy=0;float peak=0;clock_t elapsed=0;
        for(unsigned j=0;j<6000;j++){
            float l[32],r[32]={0},x[32];
            for(unsigned i=0;i<32;i++){
                rng=1664525u*rng+1013904223u;
                /* Controlled signal, +/-1/32 full scale. These raw banks
                 * have high FIR gain. Do not use full-scale noise. */
                l[i]=x[i]=j<300?((int)(rng>>16)-32768)*(1.f/1048576.f):0.f;
            }
            if(j==300){
                REQUIRE(fx_reverb_spring_hybrid_set(&a,FX_ENABLE,0));
                REQUIRE(fx_reverb_spring_hybrid_set(&b,FX_ENABLE,0));
            }
            clock_t start=clock();
            int rc=fx_reverb_spring_hybrid_process(&a,(fx_block){l,r,32});
            elapsed+=clock()-start;
            REQUIRE(rc>=0);
            REQUIRE(fx_reverb_spring_hybrid_process_mono(&b,x,32)>=0);
            for(unsigned i=0;i<32;i++){
                REQUIRE(isfinite(l[i])&&isfinite(r[i]));
                REQUIRE(!memcmp(&l[i],&x[i],sizeof l[i]));
                wet_energy+=(double)r[i]*r[i];
                peak=fmaxf(peak,fmaxf(fabsf(l[i]),fabsf(r[i])));
            }
        }
        REQUIRE(wet_energy>0.0);
        REQUIRE(peak<1.f); /* only the prescribed low-level fixture */
        REQUIRE(fx_reverb_spring_hybrid_set(&a,FX_TAILS,0));
        REQUIRE(fx_reverb_spring_hybrid_set(&b,FX_TAILS,0));
        for(unsigned j=0;j<4;j++){
            float l[32]={0},r[32]={0},x[32]={0};
            REQUIRE(fx_reverb_spring_hybrid_process(&a,(fx_block){l,r,32})>=0);
            REQUIRE(fx_reverb_spring_hybrid_process_mono(&b,x,32)>=0);
        }
        REQUIRE(!fx_reverb_spring_hybrid_active(&a)&&!fx_reverb_spring_hybrid_active(&b));
        REQUIRE(fx_reverb_spring_hybrid_set(&a,FX_TAILS,1));
        REQUIRE(fx_reverb_spring_hybrid_set(&b,FX_TAILS,1));
        printf("Measured %s: taps=1536 peak=%g wet_energy=%g host_process_seconds=%g PASS\n",
               k?"Roland":"Fisher",(double)peak,wet_energy,(double)elapsed/CLOCKS_PER_SEC);
    }
    return 0;
}
