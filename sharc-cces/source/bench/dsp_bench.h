#ifndef CP100FX_DSP_BENCH_H
#define CP100FX_DSP_BENCH_H
#include <stdint.h>

/* Versioned flat report: every field is one 32-bit word, no pointers inside.
 * Results stay in qualified SDRAM on target, outside every timed interval. */
#define DSP_BENCH_MAGIC 0x44534231u
#define DSP_BENCH_VERSION 1u
#define DSP_BENCH_CAPACITY 96u
enum { DSP_BENCH_RUNNING=1, DSP_BENCH_DONE=2, DSP_BENCH_FAILED=3, DSP_BENCH_SETUP_FAILED=4 };
enum { DSP_BENCH_EQ=1, DSP_BENCH_MASTER_EQ, DSP_BENCH_CHORUS, DSP_BENCH_FLANGER,
       DSP_BENCH_PHASER, DSP_BENCH_TREMOLO, DSP_BENCH_RF, DSP_BENCH_GATE,
       DSP_BENCH_NAM, DSP_BENCH_IR, DSP_BENCH_COMPRESSOR, DSP_BENCH_ER,
       DSP_BENCH_DELAY, DSP_BENCH_RV_CLASSIC, DSP_BENCH_RV_SPATIAL, DSP_BENCH_RV_NONLINEAR,
       DSP_BENCH_RV_LEGACY_SPRING, DSP_BENCH_SPRING_PARAMETRIC, DSP_BENCH_SPRING_HYBRID_CPU };
enum { DSP_BENCH_WARM, DSP_BENCH_DENSE, DSP_BENCH_SILENCE, DSP_BENCH_CHANGE,
       DSP_BENCH_RELEASE, DSP_BENCH_OFF, DSP_BENCH_PHASES };
enum { DSP_BENCH_ERR_SETUP=1u, DSP_BENCH_ERR_PARAM=2u, DSP_BENCH_ERR_CALLBACK=4u,
       DSP_BENCH_ERR_MODE1=8u, DSP_BENCH_ERR_NONFINITE=16u, DSP_BENCH_ERR_IDLE=32u,
       DSP_BENCH_ERR_BUDGET=64u, DSP_BENCH_ERR_PACE=128u, DSP_BENCH_ERR_STATE=256u };
typedef struct {
    uint32_t blocks, calls, changed, min_ticks, max_ticks, max_at;
    uint32_t sum_low, sum_high, over_budget, setter_max_ticks;
    uint32_t hash, peak_bits, clips, nonfinite, mode1_failures, late_pace;
} dsp_bench_phase_t;
typedef struct {
    uint32_t module, channels, variant, state_words, flags;
    uint32_t init_ticks, reset_ticks, enable_ticks, disable_ticks;
    uint32_t fixture_crc, jobs, misses;
    dsp_bench_phase_t phase[DSP_BENCH_PHASES];
} dsp_bench_row_t;
typedef struct {
    uint32_t magic, version, status, header_words, row_words, capacity;
    uint32_t rows_written, expected_rows, core_hz, budget_cycles;
    uint32_t pmctl, mode1, frames, sample_rate_rounded, empty_ticks;
    uint32_t failed_rows, clock_kind;
    dsp_bench_row_t rows[DSP_BENCH_CAPACITY];
} dsp_bench_report_t;
extern volatile dsp_bench_report_t *g_dsp_bench_report;
extern volatile unsigned int g_dsp_bench_status, g_dsp_bench_words;
/* Independent target waveform qualification, outside timed intervals. */
extern volatile unsigned int g_tremolo_saw_probe_status,g_tremolo_saw_probe_points;
extern volatile float g_tremolo_saw_probe_max_abs,g_tremolo_saw_probe_max_rel;
extern volatile unsigned g_tremolo_sine_probe_status,g_tremolo_sine_probe_points;
extern volatile float g_tremolo_sine_probe_max_abs;
extern volatile unsigned g_tremolo_control_probe_status,g_tremolo_control_probe_points,g_tremolo_control_probe_segments;
extern volatile float g_tremolo_control_probe_max_abs;
extern volatile unsigned *g_biquad_probe_report;
extern volatile unsigned g_biquad_probe_status,g_biquad_probe_words;
void cp100fx_dsp_bench_run(void);
#endif
