/* ADSP-21489 standalone experiment, no audio ISR, no FIRA manager.
 * Link the actual single-owner board/fira.c and library CPU reference.
 * Never link this main or its scratch into production. */
#include "fx.h"
#include "kernels/reverb_fast.h"
#include "fira.h"
#include <string.h>
#include <Cdef21489.h>
#include <def21489.h>
#include <sysreg.h>

enum {N=64,W=32,H=N+W-1,WARM=256,COUNT=4096,REF=262144};
typedef struct {uint32_t blocks,min_ticks,max_ticks,mean_ticks,sum_low,sum_high;} rv_stats;
typedef struct {
    int32_t status; /* 1 running, 2 pass; -1 mismatch, -2 submit, -3 timeout, -4 poll */
    uint32_t version,block,channel,sample,pmctl,pmctl1,mode1,last_fira_status;
    uint32_t reference_budget,nonfinite;
    float max_abs,relative_rms;
    rv_stats timer,cpu_scalar,cpu_paired,prepare,submit,fira_wall;
} rv_fira_report;
volatile rv_fira_report reverb_fira_report;
/* All DMA data and driver TCB must be internal normal-word SRAM (MAP). */
static float history[2][H],coeff[N],input[2][W],reference[2][W],paired[2][W];
static volatile float output[2][W];
static legacy_time_fir scalar[2],pair[2];
static uint32_t rng=1;
static inline uint32_t ticks(void){return (uint32_t)__builtin_emuclk();}
static void record(rv_stats *s,uint32_t dt)
{
    if(!s->blocks||dt<s->min_ticks)s->min_ticks=dt;
    if(dt>s->max_ticks)s->max_ticks=dt;
    uint32_t prev=s->sum_low;s->sum_low+=dt;
    if(s->sum_low<prev)++s->sum_high;
    ++s->blocks;
}
static void finish(rv_stats *s)
{
    if(s->blocks)s->mean_ticks=(uint32_t)(((double)s->sum_high*4294967296.0+s->sum_low)/s->blocks+.5);
}
static int run_fira(uint32_t *submit_ticks,uint32_t *wall_ticks)
{
    uint32_t start=ticks(),submit=0;
    for(unsigned c=0;c<2;c++){
        reverb_fira_report.channel=c;
        uint32_t begin=ticks();
        int ok=fira_submit(coeff,N,history[c],H,0,output[c],W);
        submit+=ticks()-begin;
        if(!ok)return -2;
        for(;;){
            int p=fira_poll();
            if(p==1)break;
            if(p<0)return -4;
            if(ticks()-start>=4u*REF)return -3;
        }
    }
    *wall_ticks=ticks()-start;*submit_ticks=submit;return 0;
}
int main(void)
{
    rv_stats timer={0},sc={0},pa={0},prep={0},sub={0},wall={0};
    float peak=0.f;double error=0.,power=0.;
    int status=2;
    reverb_fira_report.status=1;reverb_fira_report.version=1;
    reverb_fira_report.reference_budget=REF;reverb_fira_report.pmctl=*pPMCTL;
    reverb_fira_report.mode1=(uint32_t)sysreg_read(sysreg_MODE1);
    fira_init();reverb_fira_report.pmctl1=*pPMCTL1;
    for(unsigned i=0;i<N;i++)coeff[i]=legacy_time_fir_coeff[N-1u-i]; /* causal h */
    for(unsigned i=0;i<256u;i++){uint32_t t=ticks(),u=ticks();record(&timer,u-t);}
    for(unsigned b=0;b<WARM+COUNT;b++){
        reverb_fira_report.block=b;
        for(unsigned c=0;c<2;c++)for(unsigned i=0;i<W;i++){
            rng=1664525u*rng+1013904223u;
            input[c][i]=b<4u?(b==0&&i==c?.03125f:0.f):
                ((int)(rng>>16)-32768)*(1.f/1048576.f);
        }
        uint32_t t=ticks();
        for(unsigned i=0;i<W;i++){
            reference[0][i]=reverb_fir_tick(&scalar[0],input[0][i]);
            reference[1][i]=reverb_fir_tick(&scalar[1],input[1][i]);
        }
        uint32_t sc_dt=ticks()-t;
        t=ticks();
        for(unsigned i=0;i<W;i++){
            legacy_rv_pair y=reverb_fir_pair(&pair[0],&pair[1],(legacy_rv_pair){input[0][i],input[1][i]});
            paired[0][i]=y.a;paired[1][i]=y.b;
        }
        uint32_t pa_dt=ticks()-t;
        t=ticks();
        for(unsigned c=0;c<2;c++){
            memmove(history[c],history[c]+W,(N-1u)*sizeof(float));
            memcpy(history[c]+N-1u,input[c],W*sizeof(float));
        }
        uint32_t prep_dt=ticks()-t,sub_dt=0,wall_dt=0;
        int result=run_fira(&sub_dt,&wall_dt);
        if(result){status=result;break;}
        for(unsigned c=0;c<2;c++)for(unsigned i=0;i<W;i++){
            reverb_fira_report.channel=c;reverb_fira_report.sample=i;
            float actual=output[c][i],expected=reference[c][i];
            if(!fx_float_isfinite(actual)||!fx_float_isfinite(expected)||!fx_float_isfinite(paired[c][i])){
                ++reverb_fira_report.nonfinite;status=-1;goto done;
            }
            float diff=fabsf(actual-expected);if(diff>peak)peak=diff;
            error+=(double)diff*diff;power+=(double)expected*expected;
            /* Both CPU channels keep the same exact order; target compiler
             * and accelerator rounding are qualified here, not assumed. */
            if(memcmp(&paired[c][i],&expected,sizeof(float))||diff>3.e-6f){status=-1;goto done;}
        }
        if(b>=WARM){
            record(&sc,sc_dt);record(&pa,pa_dt);record(&prep,prep_dt);record(&sub,sub_dt);record(&wall,wall_dt);
        }
    }
done:
    reverb_fira_report.max_abs=peak;
    reverb_fira_report.relative_rms=power>0.?(float)sqrt(error/power):0.f;
    if(status==2&&reverb_fira_report.relative_rms>1.e-5f)status=-1;
    finish(&timer);finish(&sc);finish(&pa);finish(&prep);finish(&sub);finish(&wall);
    reverb_fira_report.timer=timer;reverb_fira_report.cpu_scalar=sc;reverb_fira_report.cpu_paired=pa;
    reverb_fira_report.prepare=prep;reverb_fira_report.submit=sub;reverb_fira_report.fira_wall=wall;
    reverb_fira_report.last_fira_status=fira_last_status;
    fira_abort();reverb_fira_report.status=status;
    for(;;){}
}
