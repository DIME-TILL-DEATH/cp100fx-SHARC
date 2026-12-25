#include "../config.h"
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
    put16(p + METER_EPOCH_OFFSET, x >> 16);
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
    p[METER_TAP_OFFSET] = tap;
    p[METER_FLAGS_OFFSET] = flags;
    put16(p + METER_EPOCH_OFFSET, v.epoch);
    put16(p + METER_LEFT_OFFSET, magnitude16(v.left));
    put16(p + METER_RIGHT_OFFSET, magnitude16(v.right));
}

static void read_load(volatile unsigned int *p, const cp100fx_audio_perf_t *perf)
{
    put32(p + LOAD_SEQUENCE, perf->sequence);
    put32(p + LOAD_BLOCKS, perf->blocks);
    put32(p + LOAD_BUDGET, perf->budget_cycles);
    put32(p + LOAD_WINDOWS, perf->windows);
    put32(p + LOAD_AVERAGE, perf->avg_256_cycles);
    put32(p + LOAD_WINDOW_PEAK, perf->window_max_cycles);
    put32(p + LOAD_LAST, perf->last_handler_cycles);
    put32(p + LOAD_PEAK, perf->max_handler_cycles);
}

static void read_faults(volatile unsigned int *p, const cp100fx_audio_perf_t *perf)
{
    put32(p + FAULT_SEQUENCE, perf->sequence);
    put32(p + FAULT_HANDLER_OVER, perf->handler_over_budget);
    put32(p + FAULT_OVER, perf->over_budget);
    put32(p + FAULT_LATE, perf->late_entry);
    put32(p + FAULT_HALF, perf->repeated_half);
    put32(p + FAULT_RX_REUSED, perf->rx_reused);
    put32(p + FAULT_TX_ACTIVE, perf->tx_active_after_pack);
    put32(p + FAULT_MODE1, perf->mode1_failures);
}

static int read_system(unsigned int param, volatile unsigned int *p)
{
    cp100fx_audio_perf_t perf;
    if (param == WIRE_INFO) {
        put32(p, WIRE_INFO_VALUE);
        return 1;
    }
    if (param >= WIRE_METER_BASE) {
        read_meter(param - WIRE_METER_BASE, p);
        return 1;
    }
    if (!cp100fx_audio_perf_snapshot(&perf) && !cp100fx_audio_perf_snapshot(&perf))
        return 0;
    switch (param) {
    case WIRE_BUDGET: put32(p, perf.budget_cycles); break;
    case WIRE_LOAD: read_load(p, &perf); break;
    case WIRE_FAULTS: read_faults(p, &perf); break;
    default: return 0;
    }
    return 1;
}

int control_read(unsigned int address, unsigned int param,
        volatile unsigned int *p, unsigned int n)
{
    if (!p || !n || wire_length(address, param) != n) return 0;
    if (address == (WIRE_READ | WIRE_SYSTEM)) return read_system(param, p);
    if (address != (WIRE_READ | WIRE_MASTER)) return 0;
    if (param == WIRE_PARAMS) {
        p[MASTER_LEVEL_OFFSET] = cp100fx_get_master_volume();
        p[MASTER_EXPRESSION_OFFSET] = cp100fx_get_expression_volume();
    } else {
        *p = param == WIRE_EXPRESSION ? cp100fx_get_expression_volume()
                                      : cp100fx_get_master_volume();
    }
    return 1;
}

int control_write(unsigned int address, unsigned int param,
        const volatile unsigned int *p, unsigned int n)
{
    unsigned int level, expression;
    if (!p || !n || address != WIRE_MASTER || wire_length(address, param) != n)
        return 0;
    if (param == WIRE_PARAMS) {
        level = p[MASTER_LEVEL_OFFSET];
        expression = p[MASTER_EXPRESSION_OFFSET];
    } else {
        level = param == WIRE_LEVEL ? *p : cp100fx_get_master_volume();
        expression = param == WIRE_EXPRESSION ? *p : cp100fx_get_expression_volume();
    }
    if (level > CP100FX_VOLUME_MAX || expression > CP100FX_VOLUME_MAX) return 0;
    cp100fx_set_volumes(level, expression);
    return 1;
}
