#include "legacy_filter_dynamics.h"
#include <assert.h>
#include <stdio.h>

static unsigned checks;
static void eq(float actual, double expected, double tolerance)
{
    assert(isfinite(actual));
    assert(fabs((double)actual-expected)<=tolerance);
    ++checks;
}
int main(void)
{
    const double pi=3.14159265358979323846;
    for (unsigned v=0; v<128; ++v) {
        double n=v/127.0;
        for (int hp=0; hp<=1; ++hp) {
            float fc=(float)(hp ? 20+980*n : 1000+19000*(1-n)*(1-n));
            double w=2*pi*fc, a=(96000-w)/(96000+w);
            double b=(hp?96000:w)/(96000+w);
            legacy_first_order_coeff c=legacy_first_order(fc,hp);
            eq(c.b0,b,2e-7); eq(c.b1,hp?-b:b,2e-7); eq(c.a1,a,2e-7);
            legacy_first_order_state st={0,0};
            double x1=0,y1=0;
            for (int i=0;i<64;++i) {
                float x=i==0 ? 1.0f:0.0f;
                double y=b*x+(hp?-b:b)*x1+a*y1;
                eq(legacy_first_order_tick(&st,c,x),y,3e-6);
                x1=x; y1=y;
            }
        }
        eq(legacy_comp_makeup_ratio(v),7+120*n,1e-5);
        eq(legacy_comp_slope(v),1-n,1e-7);
        eq(legacy_comp_attack_coeff(v),exp(-1000/(48000*(0.5+17*n))),1e-7);
        eq(legacy_comp_release_coeff(v),exp(-1000/(48000*(100+1000*n))),1e-7);
        int db=(int)(-87+70*n);
        legacy_gate_coeff c=legacy_gate_coefficients(db,10*v+1,10*v+10);
        eq(c.threshold,pow(10.0,db/20.0),2e-7);
        eq(c.attack,1.0/(48*(10*v+1)),2e-9);
        eq(c.decay,1.0/(48*(10*v+10)),2e-9);
    }
    legacy_gate_state s={0,0,LEGACY_GATE_CLOSED};
    legacy_gate_coeff g={0.1f,0.25f,0.25f};
    eq(legacy_gate_tick(&s,g,0.5f),0,0); assert(s.mode==LEGACY_GATE_OPENING); ++checks;
    eq(legacy_gate_tick(&s,g,0.5f),0.25,0); eq(s.envelope,0,0);
    eq(legacy_gate_tick(&s,g,0.5f),0.5,0);
    eq(legacy_gate_tick(&s,g,0.5f),0.75,0);
    eq(legacy_gate_tick(&s,g,0.5f),1,0); assert(s.mode==LEGACY_GATE_OPEN); ++checks;
    eq(legacy_gate_tick(&s,g,0),1,0); assert(s.mode==LEGACY_GATE_CLOSING); ++checks;
    eq(legacy_gate_tick(&s,g,0),0.75,0);
    eq(legacy_gate_tick(&s,g,0.5f),0.5,0); assert(s.mode==LEGACY_GATE_OPENING); ++checks;
    eq(legacy_gate_tick(&s,g,0),0.75,0);
    eq(legacy_gate_tick(&s,g,0),1,0);
    eq(legacy_gate_tick(&s,g,0),1,0); assert(s.mode==LEGACY_GATE_CLOSING); ++checks;
    for (int i=3;i>=0;--i) eq(legacy_gate_tick(&s,g,0),0.25*i,0);
    assert(s.mode==LEGACY_GATE_CLOSED); ++checks;
    printf("PASS: %u host checks\n",checks);
    return 0;
}
