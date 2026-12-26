#include "legacy_dynamics_ports.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    legacy_gate_coeff g={0};legacy_gate_state s;
    for(unsigned v=0;v<=127;v++){
        for(unsigned p=0;p<3;p++)CHECK(legacy_gate_set(&g,p,v));
        CHECK(g.threshold>0&&g.threshold<=.142f);CHECK(g.attack>0&&g.decay>0);
    }
    legacy_gate_reset(&s);CHECK(s.mode==LEGACY_GATE_CLOSED&&s.gain==0);
    g=(legacy_gate_coeff){.15f,.01f,.02f};
    s=(legacy_gate_state){0,.005f,LEGACY_GATE_CLOSING};
    CHECK(legacy_gate_tick(&s,g,.3f)==.005f-.02f);CHECK(s.mode==LEGACY_GATE_OPENING);
    s=(legacy_gate_state){0,.005f,LEGACY_GATE_CLOSING};
    CHECK(legacy_gate_tick(&s,g,.1f)==0);CHECK(s.mode==LEGACY_GATE_CLOSED);
    legacy_gate_reset(&s);CHECK(legacy_gate_process(&s,g,.3f,0)==.3f);CHECK(s.mode==LEGACY_GATE_OPENING);
    legacy_compressor_controls c;legacy_compressor_state cm;
    const uint8_t w[5]={0,0,0,0,0};CHECK(legacy_compressor_init(&c,w));
    CHECK(c.threshold_db==-24&&c.ratio_makeup==7&&c.slope==1&&c.output_db==0);
    for(unsigned v=0;v<=127;v++){
        for(unsigned p=0;p<5;p++)CHECK(legacy_compressor_set(&c,p,v));
        CHECK(c.threshold_db>=-60&&c.threshold_db<=-24);CHECK(c.output_db>=0&&c.output_db<=20);
        CHECK(c.ratio_makeup>=7&&c.ratio_makeup<=127&&c.slope>=0&&c.slope<=1);
        CHECK(isfinite(c.output_gain)&&c.attack>0&&c.attack<1&&c.release>0&&c.release<1);
    }
    CHECK(c.threshold_db==-60&&c.slope==0);CHECK(!legacy_compressor_set(&c,5,0));
    legacy_compressor_reset(&cm);CHECK(cm.envelope_db==1e-25f);
    c=(legacy_compressor_controls){.threshold_db=-24,.slope=.3f,.attack=.9f,.release=.99f,.output_gain=.8f};cm.envelope_db=10;
    float y=legacy_compressor_process(&cm,&c,.5f,1);
    CHECK(fabsf(y-.16754524409770966f)<1e-7f);CHECK(fabsf(cm.envelope_db-10.797940254211426f)<1e-6f);
    float old=cm.envelope_db;CHECK(legacy_compressor_process(&cm,&c,-.5f,0)==-.5f);CHECK(cm.envelope_db==old);
    printf("legacy_dynamics_ports PASS %u\n",checks);return 0;
}
