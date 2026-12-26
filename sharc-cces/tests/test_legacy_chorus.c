#include "legacy_chorus.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static float lut[3][65536];
static legacy_chorus_state s;
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    for(unsigned j=0;j<3;j++)for(unsigned i=0;i<65536;i++)
        lut[j][i]=.5f+.5f*sinf(((i+j*21845u)&65535u)*(6.283185307179586f/65535.0f));
    for(unsigned type=1;type<=4;type++){
        legacy_chorus_controls c={0};
        CHECK(legacy_chorus_set(&c,4,type-1));
        for(unsigned v=0;v<=127;v++){
            CHECK(legacy_chorus_set(&c,1,v));CHECK(legacy_chorus_set(&c,2,v));CHECK(legacy_chorus_set(&c,3,v));
            CHECK(c.width>=0&&c.width<=1534.5f&&c.delay<=1024&&c.step>=0&&c.step<=.0002f);
        }
        CHECK(legacy_chorus_set(&c,0,63));CHECK(legacy_chorus_set(&c,5,32));
        CHECK(!legacy_chorus_set(&c,4,4));CHECK(!legacy_chorus_set(&c,4,5));CHECK(c.type==type);
        memset(&s,0,sizeof s);c.enabled=1;s.ramp=1;
        for(unsigned i=0;i<4096;i++){
            legacy_chorus_pair y=legacy_chorus_tick(&s,&c,(legacy_chorus_pair){i==0?.1f:0,0},lut[0],lut[1],lut[2]);
            CHECK(isfinite(y.a)&&isfinite(y.b));
            if(type==1||type==3)CHECK(y.a==y.b);
            if(type==4)CHECK(y.a==-y.b);
        }
        c.enabled=0;unsigned old=s.cursor;
        legacy_chorus_pair y=legacy_chorus_tick(&s,&c,(legacy_chorus_pair){.1f,-.2f},lut[0],lut[1],lut[2]);
        CHECK(y.a==.1f&&y.b==-.2f);CHECK(s.cursor==((old-1u)&2047u));
    }
    printf("legacy_chorus PASS %u\n",checks);return 0;
}
