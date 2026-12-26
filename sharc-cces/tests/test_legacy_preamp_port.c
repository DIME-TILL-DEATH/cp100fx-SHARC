#include "legacy_preamp_port.h"
#include <assert.h>
#include <stdio.h>
static float banks[22*1024],active[1024];
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    static const float in[]={-2,-1,-.8f,-.7f,0,.1f,.22f,.5f,1,2};
    static const float out[]={-.9447345733642578f,-.8553390502929688f,-.7794737815856934f,-.699999988079071f,0,.10000000149011612f,.21994365751743317f,.30504679679870605f,.3267568349838257f,.33607733249664307f};
    for(unsigned i=0;i<sizeof in/sizeof in[0];i++)CHECK(fabsf(legacy_preamp_clip(in[i])-out[i])<1e-7f);
    legacy_preamp_controls c;CHECK(legacy_preamp_init(&c,0,127,63,63,63));
    legacy_preamp_state s={0};
    for(unsigned v=0;v<=127;v++){
        for(unsigned p=0;p<6;p++)CHECK(legacy_preamp_set(&c,p,v));
        CHECK(isfinite(c.gain)&&isfinite(c.volume));
        c.enabled=1;for(unsigned i=0;i<32;i++)CHECK(isfinite(legacy_preamp_process(&s,&c,.01f)));
    }
    c.enabled=0;float m=s.monitor;CHECK(legacy_preamp_process(&s,&c,.2f)==.2f&&s.monitor==m);
    for(unsigned i=0;i<22*1024;i++)banks[i]=(float)i/32768.f;
    int flat=0;for(unsigned type=0;type<23;type++){
        float prior=active[0];CHECK(legacy_amp_select_bank(active,banks,type,&flat));
        CHECK(flat==(type==8));
        if(flat){CHECK(active[0]==prior);continue;}
        unsigned bank=type-(type>8);
        for(unsigned i=0;i<1024;i++)CHECK(active[i]==banks[bank*1024+i]*(type==2||type==3?1.5f:1.f));
    }
    CHECK(!legacy_amp_select_bank(active,banks,23,&flat));
    printf("legacy_preamp_port PASS %u\n",checks);return 0;
}
