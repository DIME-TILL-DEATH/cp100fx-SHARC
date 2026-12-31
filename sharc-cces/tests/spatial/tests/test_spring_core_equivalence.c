#include "kernels/spring_core.h"
#include "experiments/spring/spring_lab.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static spring_core a;
static spring_lab b;
static float ir[2048];
int main(void){
    unsigned rng=123;
    for(unsigned i=0;i<2048;i++){rng=1664525u*rng+1013904223u;ir[i]=((int)(rng>>16)-32768)*(1.f/32768.f)*.01f;}
    const unsigned ns[]={0,1,1024,1536,2048};
    for(unsigned j=0;j<sizeof ns/sizeof ns[0];j++){
        unsigned n=ns[j],mode=n?1u:0u;
        assert(spring_core_init(&a,mode,n?ir:0,n,1.5f,.8f,.9f));
        assert(spring_lab_init(&b,mode,n?ir:0,n,1.5f,.8f,.9f));
        for(unsigned i=0;i<65536;i++){
            rng=1664525u*rng+1013904223u;
            float x=i==0?1.f:i<16384?((int)(rng>>16)-32768)*(1.f/32768.f):0.f;
            float y=spring_core_tick(&a,x),z=spring_lab_tick(&b,x);
            assert(!memcmp(&y,&z,sizeof y));
        }
        printf("Spring core vs lab mode=%u taps=%u exact PASS\n",mode,n);
    }
    return 0;
}
