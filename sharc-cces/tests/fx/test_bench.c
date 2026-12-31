#include "../../source/config.h"
#include "../../source/bench/dsp_bench.h"
#include "../../source/bench/fira_bench.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    unsigned int i,p,seen=0;
    const volatile dsp_bench_report_t *r;
    cp100fx_dsp_bench_run();
    r=g_dsp_bench_report;
    assert(r&&g_dsp_bench_status==DSP_BENCH_DONE&&r->status==DSP_BENCH_DONE);
    assert(r->magic==DSP_BENCH_MAGIC&&r->clock_kind==0u&&r->rows_written==r->expected_rows);
    assert(r->rows_written==(CP100FX_DSP_BENCH_REVERB?89u:65u)&&g_dsp_bench_words==17u+108u*r->rows_written);
    for(i=0;i<r->rows_written;++i){
        const volatile dsp_bench_row_t *row=&r->rows[i];
        assert(!row->flags&&row->state_words);
        seen|=1u<<(row->module-1u);
        for(p=0;p<DSP_BENCH_PHASES;++p){
            const volatile dsp_bench_phase_t *s=&row->phase[p];
            assert(s->blocks&&s->min_ticks==1u&&s->max_ticks==1u&&s->sum_low==s->blocks&&!s->sum_high);
            assert(!s->nonfinite&&!s->mode1_failures&&!s->over_budget);
        }
        assert(row->phase[DSP_BENCH_DENSE].calls==1024u);
        assert(row->phase[DSP_BENCH_OFF].calls==0u);
        if(row->module==DSP_BENCH_ER){
            assert(row->state_words>32768u);
            assert(row->phase[DSP_BENCH_RELEASE].blocks==(row->variant==2u?8192u:16u));
        }
        assert(row->phase[DSP_BENCH_CHANGE].setter_max_ticks==1u);
    }
    assert(seen==((1u<<(CP100FX_DSP_BENCH_REVERB?19u:13u))-1u-(1u<<8)-(1u<<9)));
    printf("DSP Bench: %u cases, all phases and report layout PASS (fake clock, not target timing)\n",(unsigned)r->rows_written);
    {
        const volatile fira_bench_report_t *f=g_fira_bench_report;
        assert(f&&g_fira_bench_status==2u&&f->status==2u&&f->clock_kind==0u);
        assert(f->magic==FIRA_BENCH_MAGIC&&f->rows_written==FIRA_BENCH_ROWS&&!f->failed_rows);
        assert(g_fira_bench_words==118u);
        for(i=0u;i<FIRA_BENCH_ROWS;++i)
            assert(f->rows[i].blocks==272u&&!f->rows[i].flags&&!f->rows[i].mismatches&&f->rows[i].elapsed_max_ticks);
        puts("FIRA benchmark: six isolated/queued geometry cases PASS (software model, fake clock)");
    }
    return 0;
}
