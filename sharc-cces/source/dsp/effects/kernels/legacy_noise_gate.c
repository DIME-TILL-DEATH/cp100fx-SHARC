/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_noise_gate.h"
#include <string.h>


void legacy_gate_reset(legacy_gate_state *s)
{
    *s=(legacy_gate_state){0,0,LEGACY_GATE_CLOSED};
}

int legacy_gate_set(legacy_gate_coeff *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:{int db=(int)-(17.0f+0x1.1a3468p-1f*(127.0f-v));c->threshold=expf(0x1.d791c6p-4f*db);break;}
    case 1:c->attack=1000.0f/(48000.0f*(10u*v+1u));break;
    case 2:c->decay=1000.0f/(48000.0f*(10u*v+10u));break;
    default:return 0;
    }
    return 1;
}

float legacy_gate_apply(float x,float gain,int enabled)
{return enabled?x*gain:x;}

float legacy_gate_process(legacy_gate_state *s,legacy_gate_coeff c,float x,int enabled)
{return legacy_gate_apply(x,legacy_gate_tick(s,c,x),enabled);}

legacy_gate_coeff legacy_gate_coefficients(int threshold_db,
    unsigned attack_ms, unsigned decay_ms)
{
    legacy_gate_coeff c = {expf(0.1151292546497022f*(float)threshold_db),
        1000.0f/(48000.0f*(float)attack_ms),
        1000.0f/(48000.0f*(float)decay_ms)};
    return c;
}

float legacy_gate_tick(legacy_gate_state *s, legacy_gate_coeff c, float x)
{
    const float a = fabsf(x);
    s->envelope = a > s->envelope ? a : 0.0f;
    switch (s->mode) {
    case LEGACY_GATE_CLOSED:
        if (s->envelope >= c.threshold) s->mode=LEGACY_GATE_OPENING;
        break;
    case LEGACY_GATE_OPENING:
        s->gain += c.attack;
        if (s->gain >= 1.0f) { s->gain=1.0f; s->mode=LEGACY_GATE_OPEN; }
        break;
    case LEGACY_GATE_OPEN:
        if (s->envelope < c.threshold) s->mode=LEGACY_GATE_CLOSING;
        break;
    case LEGACY_GATE_CLOSING:
        s->gain -= c.decay;
        if (s->envelope >= c.threshold) s->mode=LEGACY_GATE_OPENING;
        else if (s->gain <= 0.0f) { s->gain=0.0f; s->mode=LEGACY_GATE_CLOSED; }
        break;
    }
    return s->gain;
}

float legacy_gate_threshold_argument(uint8_t v) { return -(17.0f+70.0f*((127.0f-v)/127.0f)); }

unsigned legacy_gate_attack_control(uint8_t v) { return 10u*v+1u; }

unsigned legacy_gate_decay_control(uint8_t v) { return 10u*v+10u; }
