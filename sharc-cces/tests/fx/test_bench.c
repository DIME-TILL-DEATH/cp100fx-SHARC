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
    assert(r->rows_written==((CP100FX_DSP_BENCH_REVERB?89u:65u)+(CP100FX_CHORUS_TRIPLE_PROBE?8u:0u)+(CP100FX_DSP_BENCH_EQ?(CP100FX_EQ_ASM_PROBE?6u:0u):0u)-(CP100FX_DSP_BENCH_EQ?0u:4u)+(CP100FX_TREMOLO_SINE_PROBE?3u:0u)+(CP100FX_MOD_SHARED_PROBE?7u:0u)+(CP100FX_TREMOLO_CONTROL_PROBE?6u:0u))&&g_dsp_bench_words==17u+108u*r->rows_written);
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
    assert(seen==((1u<<(CP100FX_DSP_BENCH_REVERB?19u:13u))-1u-(1u<<8)-(1u<<9)-(CP100FX_DSP_BENCH_EQ?0u:3u)));
#if CP100FX_CHORUS_TRIPLE_PROBE
    unsigned matched=0u;
    for(i=0u;i<r->rows_written;++i){
        const volatile dsp_bench_row_t *candidate=&r->rows[i];
        if(candidate->module!=DSP_BENCH_CHORUS||candidate->variant<6u)continue;
        for(unsigned j=0u;j<r->rows_written;++j){
            const volatile dsp_bench_row_t *ref=&r->rows[j];
            if(ref->module!=DSP_BENCH_CHORUS||ref->variant!=(candidate->variant>=8u?candidate->variant-6u:candidate->variant-4u)||ref->channels!=candidate->channels)continue;
            for(p=0u;p<DSP_BENCH_PHASES;++p){
                assert(ref->phase[p].hash==candidate->phase[p].hash);
                assert(ref->phase[p].peak_bits==candidate->phase[p].peak_bits);
                assert(ref->phase[p].calls==candidate->phase[p].calls);
            }
            ++matched;
        }
    }
    assert(matched==8u);
    puts("Chorus triple candidate: all 48 same-run host phase hashes/peaks PASS");
#endif
#if CP100FX_DSP_BENCH_EQ && CP100FX_EQ_ASM_PROBE
    unsigned eq_matched=0u;
    for(i=0;i<r->rows_written;++i){
        const volatile dsp_bench_row_t *candidate=&r->rows[i];
        if((candidate->module!=DSP_BENCH_EQ&&candidate->module!=DSP_BENCH_MASTER_EQ)||(candidate->variant!=1u&&candidate->variant!=2u))continue;
        for(unsigned j=0;j<r->rows_written;++j){
            const volatile dsp_bench_row_t *ref=&r->rows[j];
            if(ref->module!=candidate->module||ref->variant!=0u||ref->channels!=candidate->channels)continue;
            for(p=0;p<DSP_BENCH_PHASES;++p){
                assert(ref->phase[p].hash==candidate->phase[p].hash);
                assert(ref->phase[p].peak_bits==candidate->phase[p].peak_bits);
                assert(ref->phase[p].calls==candidate->phase[p].calls);
            }
            ++eq_matched;
        }
    }
    assert(eq_matched==6u);
    puts("EQ cascade host schedule model: 36 same-run phase hashes/peaks PASS");
#endif
#if CP100FX_MOD_SHARED_PROBE
    unsigned shared_matched=0u;
    for(i=0u;i<r->rows_written;++i){
        const volatile dsp_bench_row_t *candidate=&r->rows[i];
        unsigned count=candidate->module==DSP_BENCH_FLANGER?2u:candidate->module==DSP_BENCH_PHASER?5u:0u;
        if(!count||candidate->variant<count)continue;
        for(unsigned j=0u;j<r->rows_written;++j){
            const volatile dsp_bench_row_t *ref=&r->rows[j];
            if(ref->module!=candidate->module||ref->variant!=candidate->variant-count||ref->channels!=candidate->channels)continue;
            for(p=0u;p<DSP_BENCH_PHASES;++p){
                assert(ref->phase[p].hash==candidate->phase[p].hash);
                assert(ref->phase[p].peak_bits==candidate->phase[p].peak_bits);
                assert(ref->phase[p].calls==candidate->phase[p].calls);
            }
            ++shared_matched;
        }
    }
    assert(shared_matched==7u);
    puts("Flanger/Phaser shared modulation: 42 same-run host phase hashes/peaks PASS");
#endif
#if CP100FX_TREMOLO_CONTROL_PROBE
    assert(g_tremolo_control_probe_status==2u&&g_tremolo_control_probe_points&&g_tremolo_control_probe_segments);
    printf("Tremolo control-rate waveform: %u points, %u segments, max abs %.9g PASS\n",
           g_tremolo_control_probe_points,g_tremolo_control_probe_segments,(double)g_tremolo_control_probe_max_abs);
#endif
#if CP100FX_TREMOLO_FAST_SAW
    assert(g_tremolo_saw_probe_status==2u&&g_tremolo_saw_probe_points==789504u);
    printf("Tremolo waveform probe: %u points, max abs %.9g, max rel %.9g PASS\n",
           g_tremolo_saw_probe_points,(double)g_tremolo_saw_probe_max_abs,(double)g_tremolo_saw_probe_max_rel);
#else
    assert(g_tremolo_saw_probe_status==0u);
#endif
#if CP100FX_TREMOLO_SINE_PROBE
    assert(g_tremolo_sine_probe_status==2u&&g_tremolo_sine_probe_points==1048704u);
    printf("Tremolo Sine waveform: %u points, max abs %.9g PASS\n",
           g_tremolo_sine_probe_points,(double)g_tremolo_sine_probe_max_abs);
#endif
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
