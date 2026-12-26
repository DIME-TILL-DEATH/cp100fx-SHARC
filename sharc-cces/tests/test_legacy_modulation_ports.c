#include "legacy_modulation_ports.h"
#include <assert.h>
#include <stdio.h>
static legacy_flanger_port fl;
static legacy_phaser_port ph;
static float sine[65536];
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    const uint8_t fv[]={63,0,64,100,127,64,32,1},pv[]={63,64,64,100,64,4,32,0};
    for(unsigned i=0;i<8;i++){CHECK(legacy_flanger_port_set(&fl,i,fv[i]));CHECK(legacy_phaser_port_set(&ph,i,pv[i]));}
    CHECK(fl.delay==1024u);CHECK(ph.stages==8u);CHECK(fl.pre&&!ph.pre);
    CHECK(!legacy_flanger_port_set(&fl,1,2));CHECK(!legacy_phaser_port_set(&ph,5,5));
    CHECK(!legacy_flanger_port_set(&fl,8,0));CHECK(!legacy_phaser_port_set(&ph,8,0));
    CHECK(!legacy_flanger_port_set(&fl,0,128));CHECK(!legacy_phaser_port_set(&ph,0,128));
    for(unsigned i=0;i<65536;i++)sine[i]=.5f+.5f*sinf(i*(6.283185307179586f/65535.0f));
    fl.enabled=ph.enabled=1;
    for(unsigned i=0;i<4096;i++){
        float x=i==0?.1f:0;
        if(i==2048)CHECK(legacy_flanger_port_set(&fl,1,1));
        CHECK(isfinite(legacy_flanger_port_tick(&fl,x,sine)));
        CHECK(isfinite(legacy_phaser_port_tick(&ph,x)));
    }
    fl.enabled=ph.enabled=0;
    CHECK(legacy_flanger_port_tick(&fl,.123f,sine)==.123f);
    CHECK(legacy_phaser_port_tick(&ph,.123f)==.123f);
    printf("legacy_modulation_ports PASS %u\n",checks);return 0;
}
