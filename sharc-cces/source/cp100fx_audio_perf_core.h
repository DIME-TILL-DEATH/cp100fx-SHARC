#ifndef CP100FX_AUDIO_PERF_CORE_H
#define CP100FX_AUDIO_PERF_CORE_H
#include "cp100fx_audio_perf.h"
/* Pure arithmetic shared by host regression and target. */
typedef struct {
    unsigned int prev_start, prev_half, have_previous;
    unsigned int sum, count, peak;
} cp100fx_perf_acc_t;

static void cp100fx_perf_clock(unsigned int pmctl, unsigned int clkin,
        unsigned int lrck_div, unsigned int frames,
        unsigned int *hz, unsigned int *budget)
{
    unsigned int mult = pmctl & 63u;
    unsigned int shift = ((pmctl >> 8) & 1u) + ((pmctl >> 6) & 3u);
    unsigned int core;
    *hz = *budget = 0u;
    if (!mult || (pmctl & ((1u << 15) | (1u << 9)))) return;
    /* CP100FX CLKIN <=25 MHz, PLLM <=63. Products fit uint32. */
    core = (clkin * mult) >> shift;
    if (core < 100000000u || core > 450000000u) return;
    *hz = core;
    *budget = (frames * lrck_div * mult) >> shift;
}

static void cp100fx_perf_record(volatile cp100fx_audio_perf_t *s,
        cp100fx_perf_acc_t *a, unsigned int start, unsigned int half,
        unsigned int elapsed)
{
    unsigned int budget = s->budget_cycles;
    if (a->have_previous) {
        unsigned int period = start - a->prev_start; /* unsigned wrap */
        s->last_period_cycles = period;
        if (period > s->max_period_cycles) s->max_period_cycles = period;
        if (budget && period > budget + budget/2u) ++s->late_entry;
        if (half == a->prev_half) ++s->repeated_half;
    }
    a->prev_start = start;
    a->prev_half = half;
    a->have_previous = 1u;
    if (!s->blocks || elapsed < s->min_cycles) s->min_cycles = elapsed;
    if (elapsed > s->max_cycles) s->max_cycles = elapsed;
    s->last_cycles = elapsed;
    ++s->blocks;
    if (budget && elapsed >= budget) ++s->over_budget;
    /* 256 x 0xFFFFFF fits 32 bits. Discard a pathological window instead
     * of silently wrapping its average; last/max and overruns still record it. */
    if (elapsed > 0xffffffu) {
        a->sum = a->count = a->peak = 0u;
        return;
    }
    a->sum += elapsed;
    if (elapsed > a->peak) a->peak = elapsed;
    if (++a->count == 256u) {
        s->avg_256_cycles = a->sum >> 8;
        s->window_max_cycles = a->peak;
        ++s->windows;
        a->sum = a->count = a->peak = 0u;
    }
}
#endif
