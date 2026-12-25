#include <assert.h>
#include <stdio.h>
#include "../source/audio/audio.h"
#include "../source/audio/audio_perf.h"
#include "../source/audio/meters.h"
#include "../source/control/registers.h"
#include "../source/control/wire.h"

int cp100fx_audio_perf_snapshot(cp100fx_audio_perf_t *out)
{
    cp100fx_audio_perf_t perf = {0};
    perf.budget_cycles = 262144u;
    *out = perf;
    return 1;
}

int main(void)
{
    unsigned int address, parameter, i, valid = 0;
    unsigned int buf[WIRE_MAX_BODY+1] = {0};
    const int stereo[] = {8388607, -8388608};
    cp100fx_audio_init();
    for (address = 0; address < 256u; ++address) {
        for (parameter = 0; parameter < 256u; ++parameter) {
            unsigned int n = wire_length(address, parameter);
            assert(n <= WIRE_MAX_BODY);
            assert(!control_write(address, parameter, buf, n+1));
            assert(!control_read(address, parameter, buf, n+1));
            if (!n) {
                assert(!control_read(address, parameter, buf, 0));
                assert(!control_write(address, parameter, buf, 0));
                continue;
            }
            ++valid;
            for (i=0; i<=WIRE_MAX_BODY; ++i) buf[i] = 0;
            buf[n] = 0xabcdefu;
            if (address & WIRE_READ) {
                assert(control_read(address, parameter, buf, n));
                for (i=0; i<n; ++i) assert(buf[i] <= 255u);
            } else if (address == WIRE_NAM) {
                /* A correctly sized frame with a zero ID and invalid CRC. */
                assert(!control_write(address, parameter, buf, n));
            } else assert(control_write(address, parameter, buf, n));
            assert(buf[n] == 0xabcdefu);
        }
    }
    assert(valid == 22);
    for (i=0; i<65536u; ++i) {
        unsigned int pair[] = {i >> 8, i & 255u};
        int ok = pair[0] <= 127 && pair[1] <= 127;
        cp100fx_set_volumes(12, 34);
        assert(control_write(WIRE_MASTER, WIRE_PARAMS, pair, 2) == ok);
        assert(cp100fx_get_master_volume() == (ok ? pair[0] : 12));
        assert(cp100fx_get_expression_volume() == (ok ? pair[1] : 34));
    }
    for (i=0; i<63; ++i) meters_process(stereo,stereo,stereo,stereo,2);
    assert(control_read(WIRE_READ, WIRE_METER_BASE, buf, 8) && !buf[1]);
    meters_process(stereo,stereo,stereo,stereo,2);
    assert(control_read(WIRE_READ, WIRE_METER_BASE, buf, 8) && buf[1]==7);
    assert(buf[2]==1 && !buf[3]);
    for (i=4; i<8; ++i) assert(buf[i]==255);
    puts("Control register sweep, atomic volume and peak window PASS");
    return 0;
}
