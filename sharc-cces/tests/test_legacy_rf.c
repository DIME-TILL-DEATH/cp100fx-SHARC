#include "legacy_resonance_filter.h"
#include <assert.h>
#include <stdio.h>
static uint32_t next(uint32_t seed,void *context)
{
    unsigned *calls=context;assert(seed==12345);++*calls;return 0x60000000u;
}
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    static const float expected[3][3]={
        {-.040695108473300934f,-.026388004422187805f,-.057803619652986526f},
        {-.04072338342666626f,-.027667418122291565f,-.061308424919843674f},
        {-.04069522023200989f,-.026390910148620605f,-.057811107486486435f}
    };
    static const float states[3][5]={
        {.1285768449306488f,-.04860073700547218f,.09169911593198776f,.05396600812673569f,.0493851862847805f},
        {.12585249543190002f,-.05578583478927612f,.09965792298316956f,.05147320032119751f,.04932628571987152f},
        {.128570556640625f,-.04861757159233093f,.09171722084283829f,.05396058410406113f,.049384955316782f}
    };
    legacy_rf_controls c={.step=.0001f,.lo=.01f,.hi=.12f,.resonance=.6f,.threshold=1.3f,.attack=.9f,.release=.99f,.volume=.8f,.external=.31f,.dry=.7f,.wet=.6f,.enabled=1};
    legacy_rf_state initial={.envelope=.2f,.phase=.31f,.random_phase=.2f,.held=.35f,.target=.4f,.seed=12345,.previous_input=.03f,.stage={-.08f,.13f,.04f,.05f}};
    for(unsigned mode=0;mode<3;mode++)for(unsigned filter=0;filter<3;filter++){
        legacy_rf_state s=initial;c.mode=mode;c.filter=filter;
        float y;CHECK(legacy_rf_process(&s,&c,.23f,0,0,&y));CHECK(fabsf(y-expected[mode][filter])<1e-7f);
        CHECK(fabsf(s.previous_input-states[mode][0])<1e-7f);
        for(unsigned j=0;j<4;j++)CHECK(fabsf(s.stage[j]-states[mode][j+1])<1e-7f);
    }
    c.mode=0;c.filter=0;
    for(unsigned lfo=1;lfo<=6;lfo++){
        legacy_rf_state s=initial;s.phase=1;s.random_phase=1.1f;c.lfo=lfo;
        float y;CHECK(!legacy_rf_process(&s,&c,.23f,0,0,&y));CHECK(s.phase==1&&s.seed==12345&&s.random_phase==1.1f);
        unsigned calls=0;CHECK(legacy_rf_process(&s,&c,.23f,next,&calls,&y));CHECK(calls==1&&s.seed==0x60000000u);
        CHECK(s.target==.375f&&s.held==.35f+.001f);CHECK(s.phase==0);CHECK(s.random_phase==(lfo==1?1.1f+c.step:c.step));
    }
    for(unsigned v=0;v<=127;v++){
        for(unsigned p=3;p<=11;p++)CHECK(legacy_rf_set(&c,p,v));
        CHECK(c.lo>=.001f&&c.lo<=.021000001f);CHECK(c.attack>0&&c.attack<1&&c.release>0&&c.release<1);
    }
    CHECK(legacy_rf_set(&c,4,0));CHECK(c.lo==.001f);CHECK(legacy_rf_set(&c,13,4));CHECK(legacy_rf_set(&c,14,210));CHECK(c.time_ms==1234);
    CHECK(!legacy_rf_set(&c,12,7));CHECK(!legacy_rf_set(&c,1,3));CHECK(!legacy_rf_set(&c,2,3));
    c.enabled=0;legacy_rf_state s=initial;float y;CHECK(legacy_rf_process(&s,&c,.23f,0,0,&y));CHECK(y==.23f&&s.phase==initial.phase&&s.stage[3]==initial.stage[3]);
    printf("legacy_rf PASS %u\n",checks);return 0;
}
