/* Standalone full A2-Full target validation; no audio or SPI integration. */
#include <stdio.h>
#include <math.h>
#include "nam_pipeline_loader.h"
#include "nam_pipeline_fixture.generated.h"

#define BUILD_ID 0x46554c31ul
#define MAGIC 0x4e414d46ul
#define ACTIVATIONS (23u*8u)
extern const float dm *NAM_IN;
extern float dm *NAM_OUT;
extern unsigned long NAM_N[2];
extern void nam_reset_c(void);
extern void nam_process_c(void);

#pragma align _LONG
static float dm input[FIXTURE_BLOCK];
#pragma align _LONG
static float dm output[FIXTURE_BLOCK];
static unsigned long dm mode_snapshot;

typedef struct {
    unsigned long magic, build_id, status, stage, checks;
    unsigned long failure_code, frame, layer, channel;
    float expected, actual, max_error;
    unsigned long cycles_min, cycles_avg, cycles_max;
    unsigned long blocks, mode_before, mode_after;
} results_t;
volatile results_t g_nam_a2_full_pipeline_results;

static unsigned long read_mode1(void)
{
    asm volatile("R1=M1; M1=1; R0=MODE1; DM(I0,M1)=R0; M1=R1;"
        : : "#i0"(&mode_snapshot) : "r0","r1","m1","memory");
    return mode_snapshot;
}

static int fail(unsigned long code,unsigned long f,unsigned long l,unsigned long c,
                float e,float a)
{
    g_nam_a2_full_pipeline_results.failure_code=code;
    g_nam_a2_full_pipeline_results.frame=f;
    g_nam_a2_full_pipeline_results.layer=l;
    g_nam_a2_full_pipeline_results.channel=c;
    g_nam_a2_full_pipeline_results.expected=e;
    g_nam_a2_full_pipeline_results.actual=a;
    return 0;
}

static int compare(float a,float e,unsigned long code,unsigned long f,
                   unsigned long l,unsigned long c)
{
    float err=fabsf(a-e);
    if (!(err<=2.0e-5f*(1.0f+fabsf(e)))) return fail(code,f,l,c,e,a);
    if (err>g_nam_a2_full_pipeline_results.max_error)
        g_nam_a2_full_pipeline_results.max_error=err;
    ++g_nam_a2_full_pipeline_results.checks;
    return 1;
}

static int mode_check(unsigned long before,unsigned long after,unsigned long f)
{
    g_nam_a2_full_pipeline_results.mode_before=before;
    g_nam_a2_full_pipeline_results.mode_after=after;
    if (before!=after) return fail(20ul,f,0,0,(float)before,(float)after);
    ++g_nam_a2_full_pipeline_results.checks;
    return 1;
}

static int reset_check(void)
{
    unsigned long before=read_mode1(), after;
    int status;
    nam_reset_c();
    after=read_mode1();
    if (!mode_check(before,after,0)) return 0;
    status=nam_pipeline_check_reset();
    if (status) return fail(30ul+(unsigned long)status,0,0,0,0,0);
    ++g_nam_a2_full_pipeline_results.checks;
    return 1;
}

static int run(unsigned int replay)
{
    unsigned long f=0, i, n, before, after, start, elapsed, total=0;
    unsigned long mn=0xfffffffful,mx=0,blocks=0;
    const volatile float dm *al=(const volatile float dm *)0xC000Cul;
    while (f<FIXTURE_FRAMES) {
        /* Second pass uses 1+7+24 frames, crossing the same 32-frame boundaries. */
        n=replay?(f%32ul==0ul?1ul:(f%32ul==1ul?7ul:24ul)):FIXTURE_BLOCK;
        for (i=0;i<n;++i) {
            input[i]=fixture_input[f+i];
            output[i]=12345.0f;
        }
        NAM_IN=input; NAM_OUT=output; NAM_N[0]=n;
        before=read_mode1();
        g_nam_a2_full_pipeline_results.frame=f;
        start=__builtin_emuclk();
        nam_process_c();
        elapsed=__builtin_emuclk()-start;
        after=read_mode1();
        if (!mode_check(before,after,f)) return 0;
        for (i=0;i<n;++i)
            if (!compare(output[i],fixture_expected[f+i],40ul,f+i,23ul,0ul)) return 0;
        if ((f+n)%32ul==0ul) {
            unsigned long snap=((f+n)/32ul-1ul)*ACTIVATIONS;
            for (i=0;i<ACTIVATIONS;++i)
                if (!compare(al[i],fixture_activations[snap+i],41ul,f+n-1ul,i/8ul,i%8ul)) return 0;
        }
        if (!replay) {
            if (elapsed<mn) mn=elapsed;
            if (elapsed>mx) mx=elapsed;
            total+=elapsed;
            ++blocks;
        }
        f+=n;
    }
    if (!replay) {
        g_nam_a2_full_pipeline_results.cycles_min=mn;
        g_nam_a2_full_pipeline_results.cycles_avg=total/blocks;
        g_nam_a2_full_pipeline_results.cycles_max=mx;
        g_nam_a2_full_pipeline_results.blocks=blocks;
    }
    return 1;
}

static void report(void)
{
    volatile results_t *r=&g_nam_a2_full_pipeline_results;
    printf("\nNAM A2 full-pipeline target test\n");
    printf("magic=0x%08lx build_id=0x%08lx status=%lu stage=%lu checks=%lu\n",
           r->magic,r->build_id,r->status,r->stage,r->checks);
    printf("failure_code=%lu frame=%lu layer=%lu channel=%lu expected=%.9g actual=%.9g max_error=%.9g\n",
           r->failure_code,r->frame,r->layer,r->channel,
           (double)r->expected,(double)r->actual,(double)r->max_error);
    printf("MODE1 before=0x%08lx after=0x%08lx\n",r->mode_before,r->mode_after);
    printf("blocks=%lu cycles/block min=%lu avg=%lu max=%lu\n",
           r->blocks,r->cycles_min,r->cycles_avg,r->cycles_max);
    printf("cycles/sample min=%lu avg=%lu max=%lu (32-frame call, wrapper included)\n",
           r->cycles_min/32ul,r->cycles_avg/32ul,(r->cycles_max+31ul)/32ul);
    puts(r->status==2ul?"A2 full-pipeline target test: PASS":"A2 full-pipeline target test: FAIL");
    fflush(stdout);
}

int main(void)
{
    int status;
    g_nam_a2_full_pipeline_results.build_id=BUILD_ID;
    g_nam_a2_full_pipeline_results.status=1;
    g_nam_a2_full_pipeline_results.stage=1;
    status=nam_pipeline_load(fixture_image,FIXTURE_WORDS);
    if (status) { fail(100ul+(unsigned long)status,0,0,0,0,0); goto failed; }
    g_nam_a2_full_pipeline_results.stage=2;
    if (!reset_check()) goto failed;
    g_nam_a2_full_pipeline_results.stage=3;
    if (!run(0)) goto failed;
    g_nam_a2_full_pipeline_results.stage=4;
    if (!reset_check()) goto failed;
    g_nam_a2_full_pipeline_results.stage=5;
    if (!run(1)) goto failed;
    g_nam_a2_full_pipeline_results.stage=6;
    g_nam_a2_full_pipeline_results.status=2;
    goto done;
failed:
    g_nam_a2_full_pipeline_results.status=3;
done:
    g_nam_a2_full_pipeline_results.magic=MAGIC;
    report();
    return g_nam_a2_full_pipeline_results.status==2ul?0:1;
}
