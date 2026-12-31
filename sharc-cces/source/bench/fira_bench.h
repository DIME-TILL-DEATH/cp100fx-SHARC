#ifndef CP100FX_FIRA_BENCH_H
#define CP100FX_FIRA_BENCH_H
#include <stdint.h>
/* Separate timing domain from CPU effect report. All times are elapsed
 * CCLK ticks, not CPU utilization or measured accelerator PCLK counters. */
#define FIRA_BENCH_MAGIC 0x46495231u
#define FIRA_BENCH_ROWS 6u
#define FIRA_BENCH_HEADER_WORDS 10u
#define FIRA_BENCH_ROW_WORDS 18u
enum { FIRA_BENCH_SETUP=1u,FIRA_BENCH_SUBMIT=2u,FIRA_BENCH_TIMEOUT=4u,
       FIRA_BENCH_OUTPUT=8u,FIRA_BENCH_PERIOD=16u,FIRA_BENCH_MODE1=32u };
typedef struct {
    uint32_t case_id,taps0,frames0,taps1,frames1,blocks;
    uint32_t submit_max_ticks,poll_call_max_ticks,first_max_ticks;
    uint32_t elapsed_min_ticks,elapsed_max_ticks,elapsed_sum_low,elapsed_sum_high;
    uint32_t over_period,max_polls,mismatches,flags,max_error_bits;
} fira_bench_row_t;
typedef struct {
    uint32_t magic,version,status,header_words,row_words,rows_written,expected_rows,budget_cycles,clock_kind,failed_rows;
    fira_bench_row_t rows[FIRA_BENCH_ROWS];
} fira_bench_report_t;
extern volatile fira_bench_report_t *g_fira_bench_report;
extern volatile unsigned g_fira_bench_status,g_fira_bench_words;
/* Stopped-audio TestBench only, after the fixed IR test has retired. */
void cp100fx_fira_bench_run(unsigned budget_cycles);
#endif
