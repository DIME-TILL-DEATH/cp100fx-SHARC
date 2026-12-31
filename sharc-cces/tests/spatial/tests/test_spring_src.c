/* Private SRC regression: compare known +0 insertion with the general
 * cascade, including signed zeros and nonzero recursive states. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fx_reverb_spring_parametric.c"
static uint32_t rng=123u;
static float value(void)
{
    rng=1664525u*rng+1013904223u;
    if((rng&15u)==0)return -0.f;
    if((rng&15u)==1)return 0.f;
    return ((int)(rng>>16)-32768)*(1.f/32768.f);
}
int main(void)
{
    for(unsigned k=0;k<4096u;k++){
        spring_core_sos a[4],b[4];
        for(unsigned i=0;i<4u;i++){
            a[i].z1=value();a[i].z2=value();
        }
        if(k<4u){a[0].z1=k&1u?-0.f:0.f;a[0].z2=k&2u?-0.f:0.f;}
        memcpy(b,a,sizeof a);
        float x=src_tick(a,0.f),y=src_rest(b,src_zero_first(b));
        assert(!memcmp(&x,&y,sizeof x)&&!memcmp(a,b,sizeof a));
        for(unsigned i=0;i<4u;i++){
            a[i].z1=value();a[i].z2=value();
        }
        if(k<4u){a[0].z1=k&1u?-0.f:0.f;a[0].z2=k&2u?-0.f:0.f;}
        memcpy(b,a,sizeof a);
        x=src24_tick(a,0.f);y=src24_rest(b,src24_zero_first(b));
        assert(!memcmp(&x,&y,sizeof x)&&!memcmp(a,b,sizeof a));
    }
    puts("Spring SRC +0 insertion: 8192 exact comparisons PASS");
    return 0;
}
