#ifndef CP100FX_AUDIO_PERF_H
#define CP100FX_AUDIO_PERF_H
/* Permanent SPORT3 instrumentation. Units: EMUCLK core cycles.
 * ISR single writer; foreground snapshot returns 0 if interrupted.
 * Counters are since DMA start or last requested reset; wrap at 2^32.
 * Budget 0 means PLL/clock assumption unavailable. */
typedef struct {
    unsigned int sequence, version, core_hz, budget_cycles;
    unsigned int blocks, last_cycles, min_cycles, max_cycles;
    unsigned int avg_256_cycles, window_max_cycles, windows;
    unsigned int last_handler_cycles, max_handler_cycles, handler_over_budget;
    unsigned int last_period_cycles, max_period_cycles;
    unsigned int over_budget, late_entry, repeated_half;
    unsigned int rx_reused, tx_active_at_pack, tx_active_after_pack;
    unsigned int entry_mode1, exit_mode1, mode1_failures;
} cp100fx_audio_perf_t;
extern volatile cp100fx_audio_perf_t cp100fx_audio_perf;
extern volatile unsigned int cp100fx_audio_perf_reset_request;
/* Call from foreground, never spin inside an ISR. 1 = coherent snapshot. */
int cp100fx_audio_perf_snapshot(cp100fx_audio_perf_t *out);
/* Consumed at next audio block. Does not stop DMA or reset audio state. */
void cp100fx_audio_perf_request_reset(void);
#endif
