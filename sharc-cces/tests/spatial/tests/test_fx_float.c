#include "fx.h"
#include <stdio.h>
int main(void)
{
    static const uint32_t edge[]={0u,0x80000000u,1u,0x80000001u,
        0x007fffffu,0x00800000u,0x3f800000u,0xbf800000u,
        0x7f7fffffu,0xff7fffffu,0x7f800000u,0xff800000u,
        0x7fc00000u,0xffc00000u,0x7f800001u,0xff800001u};
    union {float value;uint32_t bits;} sample;
    uint32_t rng=123u;
    for(unsigned i=0;i<sizeof edge/sizeof edge[0];i++){
        sample.bits=edge[i];
        if(fx_float_isfinite(sample.value)!=!!isfinite(sample.value))return 1;
    }
    for(unsigned i=0;i<1000000u;i++){
        rng=1664525u*rng+1013904223u;sample.bits=rng;
        if(fx_float_isfinite(sample.value)!=!!isfinite(sample.value))return 2;
    }
    puts("binary32 finite check: 16 edge cases + 1000000 patterns PASS");
    return 0;
}
