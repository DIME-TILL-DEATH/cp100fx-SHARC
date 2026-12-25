#include "../config.h"
#if DSP_SPI_CONTROL
#include "registers.h"
#include "wire.h"
#include "../audio/audio.h"
#include "../audio/audio_perf.h"
#include "../audio/meters.h"

static void put16(volatile unsigned int *p, unsigned int x)
{
    p[0] = x & 255u;
    p[1] = (x >> 8) & 255u;
}

static void put32(volatile unsigned int *p, unsigned int x)
{
    put16(p, x);
    put16(p + 2, x >> 16);
}

static unsigned int magnitude16(unsigned int x)
{
    /* -1.0 has magnitude 0x800000 and must not wrap to silence. */
    return x >= 0x7fffffu ? 65535u : x >> 7;
}

static void read_meter(unsigned int tap, volatile unsigned int *p)
{
    meter_sample_t v = {0, 0, 0};
    unsigned int flags = 0, point = METER_COUNT;
    if (tap == TAP_INPUT) point = METER_INPUT;
    if (tap == TAP_OUTPUT) point = METER_OUTPUT;
    if (meters_snapshot(point, &v)) {
        flags = TAP_VALID;
        if (v.left >= 0x7fffffu) flags |= TAP_CLIP_L;
        if (v.right >= 0x7fffffu) flags |= TAP_CLIP_R;
    } else {
        v.epoch = v.left = v.right = 0;
    }
    p[0] = tap;
    p[1] = flags;
    put16(p + 2, v.epoch);
    put16(p + 4, magnitude16(v.left));
    put16(p + 6, magnitude16(v.right));
}

int control_read(unsigned int address, unsigned int param,
        volatile unsigned int *p, unsigned int n)
{
    cp100fx_audio_perf_t s;
    if (!p || !n || !(address & WIRE_READ) || wire_length(address, param) != n)
        return 0;
    if (address == (WIRE_READ | WIRE_MASTER)) {
        p[0] = param == WIRE_EXPRESSION ? cp100fx_get_expression_volume()
                                        : cp100fx_get_master_volume();
        if (param == WIRE_PARAMS) p[1] = cp100fx_get_expression_volume();
    } else if (param == WIRE_INFO) {
        put32(p, WIRE_INFO_VALUE);
    } else if (param >= WIRE_METER_BASE) {
        read_meter(param - WIRE_METER_BASE, p);
    } else {
        if (!cp100fx_audio_perf_snapshot(&s) && !cp100fx_audio_perf_snapshot(&s))
            return 0;
        if (param == WIRE_BUDGET) {
            put32(p, s.budget_cycles);
        } else if (param == WIRE_LOAD) {
            put32(p, s.sequence);
            put32(p + 4, s.blocks);
            put32(p + 8, s.budget_cycles);
            put32(p + 12, s.windows);
            put32(p + 16, s.avg_256_cycles);
            put32(p + 20, s.window_max_cycles);
            put32(p + 24, s.last_handler_cycles);
            put32(p + 28, s.max_handler_cycles);
        } else {
            put32(p, s.sequence);
            put32(p + 4, s.handler_over_budget);
            put32(p + 8, s.over_budget);
            put32(p + 12, s.late_entry);
            put32(p + 16, s.repeated_half);
            put32(p + 20, s.rx_reused);
            put32(p + 24, s.tx_active_after_pack);
            put32(p + 28, s.mode1_failures);
        }
    }
    return 1;
}

int control_write(unsigned int address, unsigned int param,
        const volatile unsigned int *p, unsigned int n)
{
    unsigned int level, expression;
    if (!p || !n || address != WIRE_MASTER || wire_length(address, param) != n)
        return 0;
    level = param == WIRE_EXPRESSION ? cp100fx_get_master_volume() : p[0];
    expression = param == WIRE_LEVEL ? cp100fx_get_expression_volume() : p[n-1];
    if (level > CP100FX_VOLUME_MAX || expression > CP100FX_VOLUME_MAX) return 0;
    cp100fx_set_volumes(level, expression);
    return 1;
}
#endif
