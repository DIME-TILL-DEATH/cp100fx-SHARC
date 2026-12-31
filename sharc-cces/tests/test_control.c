#include <assert.h>
#include <stdio.h>
#include "../source/audio/audio.h"
#include "../source/audio/audio_perf.h"
#include "../source/audio/meters.h"
#include "../source/control/registers.h"
#include "../source/control/wire.h"
#include "../source/control/octets.h"
#include "../source/modules/nam/nam.h"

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
    cp100fx_dsp_chain_init();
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
            } else if (wire_is_slot(address) || address == WIRE_SYSTEM) {
                int accepted = control_write(address, parameter, buf, n);
                if (parameter >= CONTAINER_BEGIN) assert(!accepted);
            } else assert(control_write(address, parameter, buf, n));
            assert(buf[n] == 0xabcdefu);
        }
    }
    /* 1 system write, 6 system reads (including WIRE_MEMORY),
     * TAP_COUNT meter reads, 3 master writes + 3 reads. */
    assert(valid == 16u * 43u + 19u);
    buf[0] = 128u; buf[1] = 0u;
    assert(!control_write(WIRE_GATE, GATE_THRESHOLD_BYTE, buf, 2));
    buf[0] = 2u;
    assert(!control_write(WIRE_GATE, GATE_ENABLE, buf, 2));
    cp100fx_dsp_chain_init();
    buf[0] = 1u;
    assert(!control_write(WIRE_NAM, NAM_ENABLE, buf, 2));
    ((cp100fx_nam_context_t *)cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM))->status = 2; /* loaded-model fixture; no inference */
    assert(control_write(WIRE_NAM, NAM_ENABLE, buf, 2));
    assert(((cp100fx_nam_context_t *)cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM))->enable_request == 1u);
    buf[0] = 2u;
    assert(!control_write(WIRE_NAM, NAM_ENABLE, buf, 2));
    buf[0] = 0u;
    assert(control_write(WIRE_NAM, NAM_ENABLE, buf, 2));
    assert(((cp100fx_nam_context_t *)cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM))->enable_request == 0u);
    ((cp100fx_nam_context_t *)cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM))->status = 0;
    put16(buf, TYPE_CHORUS);
    assert(control_write(WIRE_SLOT_1, SLOT_TYPE, buf, 2));
    assert(control_read(WIRE_READ | WIRE_SLOT_1, SLOT_STATUS, buf, SLOT_STATUS_BYTES));
    assert(buf[SLOT_RESULT_OFFSET] == SLOT_PENDING);
    control_service();
    assert(control_read(WIRE_READ | WIRE_SLOT_1, SLOT_STATUS, buf, SLOT_STATUS_BYTES));
    assert(buf[SLOT_RESULT_OFFSET] == SLOT_OK && get16(buf + SLOT_BOUND_OFFSET) == TYPE_CHORUS);
    put16(buf, 127u);
    assert(control_write(WIRE_SLOT_1, SLOT_LOCAL_BASE + 1u, buf, 2));
    put16(buf, 256u);
    assert(!control_write(WIRE_SLOT_1, SLOT_LOCAL_BASE + 1u, buf, 2));
    assert(control_read(WIRE_READ | WIRE_SLOT_1, SLOT_STATUS, buf, SLOT_STATUS_BYTES));
    assert(buf[SLOT_RESULT_OFFSET] == SLOT_INVALID_PARAMETER && get16(buf + SLOT_VALUE_OFFSET) == 256u);
    put16(buf, TYPE_RESONANCE_FILTER);
    assert(!control_write(WIRE_SLOT_6, SLOT_TYPE, buf, 2));
    assert(control_read(WIRE_READ | WIRE_SLOT_6, SLOT_STATUS, buf, SLOT_STATUS_BYTES));
    assert(buf[SLOT_RESULT_OFFSET] == SLOT_INVALID_TYPE);
    put16(buf, WIRE_CLASSIC);
    assert(!control_write(WIRE_SYSTEM, WIRE_PRESET_MODE, buf, 2));
    assert(control_read(WIRE_READ | WIRE_SYSTEM, WIRE_PRESET_MODE, buf, MODE_STATUS_BYTES));
    assert(get16(buf) == WIRE_A2FULL && get16(buf + 4) == SLOT_UNSUPPORTED);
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
