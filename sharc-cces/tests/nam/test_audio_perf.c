#include <assert.h>
#include "../../source/cp100fx_audio_perf_core.h"

int main(void)
{
    cp100fx_audio_perf_t s = {0};
    cp100fx_perf_acc_t a = {0};
    unsigned int hz, budget, i, start = 0xffff0000u;
    cp100fx_perf_clock(0x00d20010u, 25000000u, 512u, 32u, &hz, &budget);
    assert(hz == 400000000u && budget == 262144u);
    cp100fx_perf_clock(0x00c28010u, 25000000u, 512u, 32u, &hz, &budget);
    assert(!hz && !budget);
    s.budget_cycles = 262144u;
    for (i = 0; i < 256u; ++i) {
        cp100fx_perf_record(&s, &a, start, i & 1u, 230000u + (i & 1u));
        start += s.budget_cycles;
    }
    assert(s.blocks == 256u && s.min_cycles == 230000u && s.max_cycles == 230001u);
    assert(s.windows == 1u && s.avg_256_cycles == 230000u && s.window_max_cycles == 230001u);
    assert(s.last_period_cycles == 262144u && !s.late_entry && !s.repeated_half && !s.over_budget);
    cp100fx_perf_record(&s, &a, start + s.budget_cycles, 1u, 262144u);
    assert(s.late_entry == 1u && s.repeated_half == 1u && s.over_budget == 1u);
    assert(s.max_cycles == 262144u && s.last_period_cycles == 524288u);
    cp100fx_perf_record(&s, &a, start + 2u*s.budget_cycles, 0u, 0x1000000u);
    assert(s.over_budget == 2u && a.count == 0u && a.sum == 0u);
    return 0;
}
