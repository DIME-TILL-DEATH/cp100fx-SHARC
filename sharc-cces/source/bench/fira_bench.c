#include "../config.h"
#include "fira_bench.h"
#if CP100FX_DSP_BENCH
#include "../dsp/accel_resource.h"
#include "../memory/fx_pool.h"
#include "../modules/ir/ir.h"
#include "../dsp/dsp_chain.h"
#include <stddef.h>
#include <string.h>
#include <float.h>

typedef char fira_row_layout[(sizeof(fira_bench_row_t)==FIRA_BENCH_ROW_WORDS*sizeof(uint32_t))?1:-1];
typedef char fira_header_layout[(offsetof(fira_bench_report_t,rows)==FIRA_BENCH_HEADER_WORDS*sizeof(uint32_t))?1:-1];
volatile fira_bench_report_t *g_fira_bench_report;
volatile unsigned g_fira_bench_status,g_fira_bench_words;
#ifdef CP100FX_DSP_BENCH_HOST
static unsigned fake;
static unsigned ticks(void){return ++fake;}
static unsigned mode1(void){return 0u;}
static fira_bench_report_t host_report;
static float host_coeff[4096],host_history[4127];
static volatile float host_output[32];
#else
#include <Cdef21489.h>
#include <sysreg.h>
#include "../memory/sdram_pool.h"
static unsigned ticks(void){return (unsigned)__builtin_emuclk();}
static unsigned mode1(void){return (unsigned)sysreg_read(sysreg_MODE1);}
#endif
typedef struct {
    unsigned taps,frames,length,cursor,pool_owner;
    float *coeff,*history;
    volatile float *output;
    cp100fx_accel_handle_t handle;
} stream_t;
typedef struct {unsigned taps0,frames0,taps1,frames1,pclk0,pclk1;} case_t;
/* Admission estimates only: exact duration is the output of this probe.
 * Sequential software-dispatched FIFO, no claim of production scheduling. */
static const case_t cases[FIRA_BENCH_ROWS]={
    {64,32,0,0,881,0},
    {1536,16,0,0,12450,0},
    {2048,16,0,0,16610,0},
    {4096,32,0,0,49604,0},
    {64,32,64,32,881,881},
    {4096,32,1536,16,49604,12450}
};
static unsigned bits(float f){union {float f;uint32_t u;} v;v.f=f;return v.u;}
static float from_bits(unsigned u){union {float f;uint32_t u;} v;v.u=u;return v.f;}
static void maxu(uint32_t *p,unsigned v){if(v>*p)*p=v;}
static int prepare(stream_t *s,unsigned taps,unsigned frames,unsigned owner,unsigned pclk)
{
    s->taps=taps;s->frames=frames;s->length=taps+frames-1u;
    if(taps==4096u){
#ifdef CP100FX_DSP_BENCH_HOST
        s->coeff=host_coeff;s->history=host_history;s->output=host_output;
#else
        cp100fx_ir_context_t *ir=cp100fx_dsp_context(CP100FX_DSP_MODULE_IR);
        if(!ir||ir->ir_state!=IR_OFF||ir->inflight||ir->accel)return 0;
        s->coeff=ir->coefficients[0];s->history=ir->history;s->output=ir->output[0];
#endif
    }else{
        unsigned aligned_history=(s->length+1u)&~1u;
        float *p=cp100fx_fx_pool_allocate(owner,(taps+aligned_history+frames)*sizeof(float));
        if(!p)return 0;
        s->pool_owner=owner;s->coeff=p;s->history=p+taps;s->output=p+taps+aligned_history;
    }
    memset(s->coeff,0,taps*sizeof(float));
    memset(s->history,0,s->length*sizeof(float));
    s->coeff[0]=.5f;s->coeff[taps/2u]=-.125f;s->coeff[taps-1u]=.25f;
    {
        const cp100fx_accel_request_t r={owner,CP100FX_ACCEL_FIR,taps,frames,pclk};
        s->handle=cp100fx_accel_request(&r);
    }
    return s->handle&&cp100fx_accel_status(s->handle)==CP100FX_ACCEL_GRANTED;
}
static void release(stream_t *s)
{
    if(s->handle)(void)cp100fx_accel_retire(s->handle);
    if(s->pool_owner)(void)cp100fx_fx_pool_release(s->pool_owner);
}
static void push(stream_t *s,unsigned n,unsigned salt)
{
    for(unsigned i=0u;i<s->frames;++i){
        unsigned x=(n*s->frames+i)*37u+salt*13u;
        s->history[s->cursor]=(float)((int)(x&255u)-128)*(1.f/1024.f);
        if(++s->cursor==s->length)s->cursor=0u;
    }
}
static int submit(stream_t *s)
{
    const cp100fx_accel_job_t j={s->coeff,s->history,s->output,s->taps,s->length,s->cursor,s->frames};
    return cp100fx_accel_submit(s->handle,&j);
}
static void verify(const stream_t *s,fira_bench_row_t *r)
{
    for(unsigned i=0u;i<s->frames;++i){
        unsigned p=(s->cursor+s->taps-1u+i)%s->length;
        unsigned mid=(p+s->length-s->taps/2u)%s->length;
        unsigned last=(p+s->length-(s->taps-1u))%s->length;
        float want=.5f*s->history[p]-.125f*s->history[mid]+.25f*s->history[last];
        float got=s->output[i],err=got-want;
        if(!(got>=-FLT_MAX&&got<=FLT_MAX)){++r->mismatches;r->flags|=FIRA_BENCH_OUTPUT;continue;}
        if(err<0.f)err=-err;
        if(err>from_bits(r->max_error_bits))r->max_error_bits=bits(err);
        if(err>1.e-7f){++r->mismatches;r->flags|=FIRA_BENCH_OUTPUT;}
    }
}
static int run_case(unsigned id,unsigned budget,fira_bench_row_t *r)
{
    const case_t *c=&cases[id];
    stream_t s[2]={{0},{0}};
    unsigned count=c->taps1?2u:1u,before=mode1();
    r->case_id=id;r->taps0=c->taps0;r->frames0=c->frames0;r->taps1=c->taps1;r->frames1=c->frames1;
    if(!prepare(&s[0],c->taps0,c->frames0,1u,c->pclk0)||
       (count==2u&&!prepare(&s[1],c->taps1,c->frames1,2u,c->pclk1))){
        r->flags|=FIRA_BENCH_SETUP;goto clean;
    }
    for(unsigned n=0u;n<272u;++n){
        unsigned start,elapsed,polls=0u;
        for(unsigned i=0u;i<count;++i)push(&s[i],n,i+1u);
        start=ticks();
        for(unsigned i=0u;i<count;++i)if(!submit(&s[i])){
            r->flags|=FIRA_BENCH_SUBMIT;goto quarantine;
        }
        maxu(&r->submit_max_ticks,ticks()-start);
        for(unsigned i=0u;i<count;++i){
            int result;
            do{
                unsigned begin=ticks();
                result=cp100fx_accel_poll(s[i].handle);
                unsigned end=ticks();
                elapsed=end-start;
                maxu(&r->poll_call_max_ticks,end-begin);
                ++polls;
                if(result<0){r->flags|=FIRA_BENCH_SUBMIT;goto quarantine;}
                if(!result&&elapsed>=2u*budget){r->flags|=FIRA_BENCH_TIMEOUT;goto quarantine;}
            }while(!result);
            if(!i)maxu(&r->first_max_ticks,elapsed);
        }
        /* Elapsed includes polling instrumentation; output checks are outside. */
        elapsed=ticks()-start;
        maxu(&r->max_polls,polls);
        if(!r->blocks||elapsed<r->elapsed_min_ticks)r->elapsed_min_ticks=elapsed;
        maxu(&r->elapsed_max_ticks,elapsed);
        {
            uint32_t old=r->elapsed_sum_low;
            r->elapsed_sum_low+=elapsed;if(r->elapsed_sum_low<old)++r->elapsed_sum_high;
        }
        ++r->blocks;
        if(elapsed>=budget){++r->over_period;r->flags|=FIRA_BENCH_PERIOD;}
        for(unsigned i=0u;i<count;++i)verify(&s[i],r);
        if(mode1()!=before){r->flags|=FIRA_BENCH_MODE1;goto quarantine;}
        if(r->flags&FIRA_BENCH_OUTPUT)goto clean;
    }
clean:
    if(mode1()!=before){r->flags|=FIRA_BENCH_MODE1;goto quarantine;}
    for(unsigned i=0u;i<count;++i)release(&s[i]);
    return 1; /* ordinary diagnostic failure can still report later cases */
quarantine:
    if(s[0].handle)cp100fx_accel_fault(s[0].handle);
    /* Do not release potentially DMA-owned SRAM after unqualified abort. */
    return 0;
}
void cp100fx_fira_bench_run(unsigned budget)
{
    fira_bench_report_t *r;
    g_fira_bench_status=1u;g_fira_bench_words=0u;g_fira_bench_report=0;
#ifdef CP100FX_DSP_BENCH_HOST
    r=&host_report;fake=0u;
#else
    r=cp100fx_sdram_pool_allocate(0x46495242u,(unsigned)(sizeof *r/sizeof(uint32_t)));
#endif
    if(!r||!budget||budget>0x7fffffffu){g_fira_bench_status=4u;return;}
    memset(r,0,sizeof *r);
    r->magic=FIRA_BENCH_MAGIC;r->version=1u;r->status=1u;
    r->header_words=FIRA_BENCH_HEADER_WORDS;r->row_words=FIRA_BENCH_ROW_WORDS;
    r->expected_rows=FIRA_BENCH_ROWS;r->budget_cycles=budget;
#ifndef CP100FX_DSP_BENCH_HOST
    r->clock_kind=1u;
#endif
    g_fira_bench_report=r;g_fira_bench_words=FIRA_BENCH_HEADER_WORDS;
    /* Stopped-audio experiment only. No simultaneous FIRA/IIRA selection. */
    cp100fx_accel_init(budget/2u);
    for(unsigned i=0u;i<FIRA_BENCH_ROWS;++i){
        fira_bench_row_t row={0};
        int ok=run_case(i,budget,&row);
        r->rows[i]=row;
        if(row.flags)++r->failed_rows;
        ++r->rows_written;
        g_fira_bench_words=FIRA_BENCH_HEADER_WORDS+FIRA_BENCH_ROW_WORDS*r->rows_written;
        if(!ok)break;
    }
    r->status=r->failed_rows||r->rows_written!=r->expected_rows?3u:2u;
    g_fira_bench_status=r->status;
}
#endif
