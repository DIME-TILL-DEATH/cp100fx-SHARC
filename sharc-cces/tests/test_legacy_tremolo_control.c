#include "../source/legacy_modules/legacy_tremolo_control.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
static unsigned bits(float f) { unsigned u; memcpy(&u,&f,4); return u; }
int main(void) {
    assert(bits(0.0003f)==0x399d4952u);
    assert(bits(0.000001f)==0x358637bdu);
    assert(bits(0.02083333395421505f)==0x3caaaaabu);
    assert(bits(0.007874015718698502f)==0x3c010204u);
    assert(bits(0.006299212574958801f)==0x3bce69a0u);
    assert(bits(0.0005f)==0x3a03126fu);
    float prior_rate=-1.0f, prior_depth=-1.0f, prior_shape=INFINITY;
    double max_rate=0,max_depth=0,max_shape=0,max_threshold=0,max_time=0;
    for (unsigned i=0;i<128;++i) {
        double x=i/127.0;
        float r=legacy_tremolo_rate_step(i), d=legacy_tremolo_intensity(i);
        legacy_tremolo_modulation m=legacy_tremolo_lfo_mod(i);
        assert(r>prior_rate && d>prior_depth && m.shaping<=prior_shape);
        prior_rate=r; prior_depth=d; prior_shape=m.shaping;
        assert(fabs(m.normalized-x)<1e-6);
        max_rate=fmax(max_rate,fabs(r-(1e-6+0.0003*x*x)));
        max_depth=fmax(max_depth,fabs(d-1.5*sqrt(x)));
        max_shape=fmax(max_shape,fabs(m.shaping-(0.0005+20*pow(1-x,8))));
        max_threshold=fmax(max_threshold,fabs(m.threshold-(.1+.8*x)));
    }
    for (unsigned i=1;i<=2730;++i) {
        float s=legacy_tremolo_time_step(i);
        max_time=fmax(max_time,fabs(s-1.0/(48*i)));
    }
    assert(max_rate<1e-9 && max_depth<1e-6 && max_shape<1e-5 && max_threshold<1e-6 && max_time<1e-8);
    printf("PASS: 128 UI values, 2730 positive TAP times, six literal bit checks\nmax abs errors rate=%g depth=%g shape=%g threshold=%g tap=%g\n",max_rate,max_depth,max_shape,max_threshold,max_time);
    return 0;
}
