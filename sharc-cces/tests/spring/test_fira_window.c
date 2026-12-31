#include "spring_fira_window.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define W CP100FX_SPRING_FIRA_FRAMES
#define N CP100FX_SPRING_FIRA_MAX_TAPS
static float ring[N+W-1], coeff[N], oracle[N], input[W];
static void check(unsigned taps)
{
    unsigned length=cp100fx_spring_fira_ring_words(taps),cursor=0u,oc=0u;
    memset(ring,0,sizeof ring);memset(oracle,0,sizeof oracle);
    for(unsigned i=0;i<taps;++i)coeff[i]=(float)((int)(i%17u)-8)*0.0009765625f;
    /* More than two full history wraps; distinct deterministic samples. */
    for(unsigned block=0u;block<2u*length/W+7u;++block){
        for(unsigned j=0u;j<W;++j)
            input[j]=(float)((int)((block*W+j)%257u)-128)*0.0009765625f;
        assert(cp100fx_spring_fira_push(ring,length,taps,&cursor,input));
        for(unsigned j=0u;j<W;++j){
            float a=0.f,b=0.f;
            oracle[oc]=input[j];
            for(unsigned k=0u;k<taps;++k){
                a+=coeff[k]*oracle[(oc+taps-k)%taps];
                b+=coeff[k]*ring[(cursor+taps-1u+j+length-k)%length];
            }
            assert(a==b);
            if(++oc==taps)oc=0u;
        }
    }
}
int main(void)
{
    const unsigned ns[]={1,2,15,16,17,64,1024,1536,2048};
    for(unsigned i=0;i<sizeof ns/sizeof ns[0];++i)check(ns[i]);
    assert(!cp100fx_spring_fira_ring_words(0u));
    assert(!cp100fx_spring_fira_ring_words(N+1u));
    puts("Spring FIRA N+15 window geometry PASS (software oracle only)");
    return 0;
}
