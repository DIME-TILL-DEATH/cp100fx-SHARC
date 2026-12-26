#include "legacy_tremolo.h"
#include <assert.h>
#include <stdio.h>
static float lut[65536];
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    static const float expected[3][7]={
        {.9927251935005188f,.007272511720657349f,.6065473556518555f,1.4934546947479248f,.7900000214576721f,.9099999666213989f,.4f},
        {0,1,1.5f,.6000000238418579f,.8100000023841858f,.8899999856948853f,.4f},
        {.8218069672584534f,.41252198815345764f,.7603737711906433f,1.1287301778793335f,.7900000214576721f,.9099999666213989f,.5499999523162842f}
    };
    for(unsigned i=0;i<65536;i++)lut[i]=(float)sin(i*6.283185307179586/65535.0);
    legacy_tremolo_state s;
    for(unsigned type=0;type<3;type++){
        legacy_tremolo_init(&s);s.phase=.3f;s.step=.0001f;s.depth=.9f;s.mod=(legacy_tremolo_modulation){.4f,.3f,.4f};s.gain=(legacy_tremolo_pair){.8f,.9f};s.type=type;s.stereo=s.enabled=1;
        legacy_tremolo_tick(&s,lut);
        const float got[]={s.wave.a,s.wave.b,s.target.a,s.target.b,s.gain.a,s.gain.b,s.mod.threshold};
        for(unsigned j=0;j<7;j++)CHECK(fabsf(got[j]-expected[type][j])<1e-7f);
        CHECK(s.phase==.3000999987125397f&&s.phase_b==.8000999689102173f);
        for(unsigned v=0;v<=127;v++){
            CHECK(legacy_tremolo_set(&s,0,v));CHECK(legacy_tremolo_set(&s,1,v));CHECK(legacy_tremolo_set(&s,2,v));
            for(unsigned i=0;i<128;i++){
                legacy_tremolo_pair y=legacy_tremolo_process(&s,(legacy_tremolo_pair){.25f,-.2f},lut);
                CHECK(isfinite(y.a)&&isfinite(y.b));CHECK(s.phase>=0&&s.phase<=1&&s.phase_b>=0&&s.phase_b<=1);
            }
        }
        s.enabled=0;float phase=s.phase;
        legacy_tremolo_pair y=legacy_tremolo_process(&s,(legacy_tremolo_pair){.25f,-.2f},lut);
        CHECK(y.a==.25f&&y.b==-.2f&&s.phase==phase);CHECK(s.gain.a==1&&s.gain.b==1);
        legacy_tremolo_tick(&s,lut);CHECK(s.gain.a==1&&s.gain.b==1);
    }
    CHECK(legacy_tremolo_set(&s,4,0x04));CHECK(legacy_tremolo_set(&s,5,0xd2));CHECK(s.time_ms==1234);CHECK(s.step==legacy_tremolo_time_step(1234));
    CHECK(!legacy_tremolo_set(&s,6,3));CHECK(!legacy_tremolo_set(&s,3,2));CHECK(!legacy_tremolo_set(&s,0,128));
    CHECK(legacy_tremolo_set(&s,4,0));CHECK(!legacy_tremolo_set(&s,5,0));
    printf("legacy_tremolo PASS %u\n",checks);return 0;
}
