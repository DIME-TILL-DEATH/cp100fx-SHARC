#include "legacy_delay_control.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static double max_error;
static void check(float actual, double expected, double tolerance)
{
    double error = fabs((double)actual - expected);
    if (error > max_error) max_error = error;
    assert(error <= tolerance);
}

int main(void)
{
    for (unsigned v = 0; v <= 127; ++v) {
        double n = (double)v / 127.0;
        double mix = fmin(1.0, pow((double)v / 63.0, 2.0));
        legacy_delay_pan_t p = legacy_delay_pan((uint8_t)v);
        check(legacy_delay_wet1((uint8_t)v), mix, 2e-7);
        check(legacy_delay_feedback((uint8_t)v), n, 2e-7);
        check(legacy_delay_wet2((uint8_t)v), n, 2e-7);
        check(p.a, fmin(1.0, (double)v / 63.0), 2e-7);
        check(p.b, fmin(1.0, (127.0-v) / 63.0), 2e-7);
        check(legacy_delay_lpf_argument((uint8_t)v), 1000.0 + 19000.0*pow(1.0-n,2.0), 0.004);
        check(legacy_delay_hpf_argument((uint8_t)v), 20.0 + 980.0*pow(n,2.0), 0.0002);
        check(legacy_delay_modulation_amount((uint8_t)v), 510.0*pow(n,2.0), 0.0001);
        check(legacy_delay_modulation_step((uint8_t)v), 0.00001 + 0.0002*pow(n,2.0), 1e-10);
    }
    for (unsigned ms = 1; ms <= 2730; ++ms) {
        assert(legacy_delay_time_ticks((uint16_t)ms) == ms * 24u);
        assert(legacy_delay_tap_reload((uint16_t)ms) == ms * 48u);
    }
    assert(legacy_delay_time_ticks(2730) == 65520u);
    assert(legacy_delay_time_ticks(2730) < 65536u);
    assert(legacy_delay_pan(63).a == 1.0f && legacy_delay_pan(63).b == 1.0f);
    assert(legacy_delay_pan(64).a == 1.0f && legacy_delay_pan(64).b == 1.0f);
    printf("PASS: 128 UI values x 9 laws, 2730 times x 2 laws; max absolute error across mixed units %.9g\n", max_error);
    return 0;
}
