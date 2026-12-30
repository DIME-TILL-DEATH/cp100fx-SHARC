#include "../config.h"
#include "modules.h"
#include "octets.h"
#include "wire.h"
#include "../audio/audio.h"
#include "../audio/audio_perf.h"
#include "../audio/meters.h"
#include "../memory/sdram.h"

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

static void read_memory(volatile unsigned int *p)
{
#if CP100FX_STAGE_EXTERNAL
    put32(p + MEMORY_STATUS, cp100fx_sdram_report.status);
    put32(p + MEMORY_TESTED, cp100fx_sdram_report.tested_words);
    put32(p + MEMORY_AVAILABLE, cp100fx_sdram_cold_words());
    put32(p + MEMORY_CLOCK, cp100fx_sdram_report.sdclk_hz);
    put32(p + MEMORY_OFFSET, cp100fx_sdram_report.offset);
    put32(p + MEMORY_EXPECTED, cp100fx_sdram_report.expected);
    put32(p + MEMORY_OBSERVED, cp100fx_sdram_report.observed);
    put32(p + MEMORY_SDSTAT, cp100fx_sdram_report.sdstat);
#else
    unsigned int i;
    for (i = 0; i < MEMORY_BYTES; ++i) p[i] = 0u;
#endif
}

int system_read(unsigned int param, volatile unsigned int *p)
{
    cp100fx_audio_perf_t perf;
    if (param == WIRE_INFO) {
        put32(p, WIRE_INFO_VALUE);
        return 1;
    }
    if (param == WIRE_MEMORY) {
        read_memory(p);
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
