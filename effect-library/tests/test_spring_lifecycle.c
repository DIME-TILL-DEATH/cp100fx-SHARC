/* Exercise settled/dynamic block paths and retirement boundaries against
 * the frozen scalar oracle, independently of host block partition. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#if SPRING_TEST_HYBRID
#include "fx_reverb_spring_hybrid.h"
#define T fx_reverb_spring_hybrid
#else
#include "fx_reverb_spring_parametric.h"
#define T fx_reverb_spring_parametric
#endif
#define CAT_(a,b) a##b
#define CAT(a,b) CAT_(a,b)
#define F(suffix) CAT(T,suffix)
void old_init(unsigned mode,const float *ir,unsigned n);
void old_set(unsigned p,unsigned v);
void old_process(float *l,float *r,unsigned n);
#ifdef SPRING_PASS1_CHECK
void old_check(const T *s);
#endif
static T a,b,fade_base;
#if SPRING_TEST_HYBRID
static float ir[2048];
#endif
static uint32_t rng;
static unsigned processed;
static void param(unsigned p,unsigned v)
{
    assert(F(_set)(&a,p,v)&&F(_set)(&b,p,v));old_set(p,v);
}
static void run(unsigned blocks,unsigned excite)
{
    for(unsigned j=0;j<blocks;j++){
        float l[65],r[65],x[65],ol[65],orr[65];
        rng=1664525u*rng+1013904223u;
        unsigned n=1u+(rng>>16)%65u;
        for(unsigned i=0;i<n;i++){
            rng=1664525u*rng+1013904223u;
            l[i]=excite?((int)(rng>>16)-32768)*(1.f/1048576.f):0.f;
            if((i&7u)==0)l[i]=-0.f;
            rng=1664525u*rng+1013904223u;
            r[i]=((int)(rng>>16)-32768)*(1.f/1048576.f);
            x[i]=ol[i]=l[i];orr[i]=r[i];
        }
        assert(F(_process)(&a,(fx_block){l,r,n})>=0);
        old_process(ol,orr,n);
        for(unsigned i=0;i<n;i++)assert(F(_process_mono)(&b,x+i,1)>=0);
        assert(!memcmp(l,ol,n*sizeof(float))&&!memcmp(r,orr,n*sizeof(float)));
        assert(!memcmp(l,x,n*sizeof(float)));
        assert(!memcmp(&a,&b,sizeof a));
#ifdef SPRING_PASS1_CHECK
        old_check(&a);
#endif
        processed+=n;
    }
}
/* Inject only the near-deadline counter to exercise the otherwise rare
 * 12-second cap. Compare retirement across a single large block and
 * sample calls; the first forced sample retains full wet gain. */
static void limit_boundary(unsigned taps)
{
    F(_init)(&a);
#if SPRING_TEST_HYBRID
    assert(F(_bind_ir)(&a,FX_SPRING_TANK,ir,taps));
#else
    (void)taps;
#endif
    assert(F(_set)(&a,FX_ENABLE,1));
    float warm[128]={.03125f};
    assert(F(_process_mono)(&a,warm,128)==1);
    assert(F(_set)(&a,FX_ENABLE,0));
    memset(warm,0,sizeof warm);
    assert(F(_process_mono)(&a,warm,128)==1);
    assert(a.tail.excited&&!a.tail.forced&&a.tail.wet==1.f&&a.tail.send==0.f&&a.tail.dry==1.f);
    a.released=12u*FX_SAMPLE_RATE-3u;a.tail.quiet=0;b=a;
    float l[160],x[160];
    for(unsigned i=0;i<160;i++)l[i]=x[i]=.125f;
    assert(F(_process_mono)(&a,l,160)==1);
    for(unsigned i=0;i<160;i++){
        assert(F(_process_mono)(&b,x+i,1)>=0);
        if(i==2u)assert(b.tail.forced&&b.tail.wet==1.f);
        if(i==3u)assert(b.tail.wet==127.f/128.f);
        if(i==130u)assert(!F(_active)(&b));
        if(i>130u)assert(x[i]==.125f);
    }
    assert(!memcmp(l,x,sizeof l)&&!memcmp(&a,&b,sizeof a));
    assert(a.released==12u*FX_SAMPLE_RATE&&!F(_active)(&a));
}
/* Exercise every reachable wet grid value, including blocks extending
 * past retirement, and a re-enable in the middle of the final fade.
 * State injection is test-only; the history comes from normal processing. */
static void final_fade_grid(unsigned taps)
{
    F(_init)(&a);
#if SPRING_TEST_HYBRID
    assert(F(_bind_ir)(&a,FX_SPRING_TANK,ir,taps));
#else
    (void)taps;
#endif
    assert(F(_set)(&a,FX_ENABLE,1));
    float warm[128]={.03125f};
    assert(F(_process_mono)(&a,warm,128)==1);
    assert(F(_set)(&a,FX_ENABLE,0));
    memset(warm,0,sizeof warm);
    assert(F(_process_mono)(&a,warm,128)==1);
    assert(F(_set)(&a,FX_TAILS,0));
    assert(a.tail.excited&&a.tail.forced&&!a.tail.send&&a.tail.dry==1.f);
    fade_base=a;
    const unsigned limit=12u*FX_SAMPLE_RATE;
    float l[FX_FADE_FRAMES+5u],r[FX_FADE_FRAMES+5u];
    float x[FX_FADE_FRAMES+5u],y[FX_FADE_FRAMES+5u];
    for(unsigned k=1;k<=FX_FADE_FRAMES;k++){
        a=fade_base;a.tail.wet=(float)k/FX_FADE_FRAMES;
        a.released=k&1u?limit-3u:100u;
        unsigned start=a.released,n=k+5u;b=a;
        for(unsigned i=0;i<n;i++){
            l[i]=x[i]=(i&1u)?-.125f:-0.f;
            r[i]=y[i]=(i&1u)?0.f:.25f;
        }
        assert(F(_process)(&a,(fx_block){l,r,n})==1);
        for(unsigned i=0;i<n;i++){
            assert(F(_process)(&b,(fx_block){x+i,y+i,1})==(i<k?1:0));
            if(i>=k){
                float dry_l=(i&1u)?-.125f:-0.f,dry_r=(i&1u)?0.f:.25f;
                assert(!memcmp(x+i,&dry_l,sizeof(float))&&!memcmp(y+i,&dry_r,sizeof(float)));
            }
        }
        assert(!memcmp(l,x,n*sizeof(float))&&!memcmp(r,y,n*sizeof(float)));
        assert(!memcmp(&a,&b,sizeof a)&&!F(_active)(&a)&&a.tail.wet==0.f);
        assert(a.released==start+(k<limit-start?k:limit-start));
    }
    a=b=fade_base;
    for(unsigned i=0;i<17;i++)l[i]=x[i]=-.125f;
    assert(F(_process_mono)(&a,l,17)==1);
    for(unsigned i=0;i<17;i++)assert(F(_process_mono)(&b,x+i,1)==1);
    assert(!memcmp(l,x,17*sizeof(float))&&!memcmp(&a,&b,sizeof a));
    assert(F(_set)(&a,FX_ENABLE,1)&&F(_set)(&b,FX_ENABLE,1));
    for(unsigned i=0;i<65;i++)l[i]=x[i]=.125f;
    assert(F(_process_mono)(&a,l,65)==1);
    for(unsigned i=0;i<65;i++)assert(F(_process_mono)(&b,x+i,1)==1);
    assert(!memcmp(l,x,65*sizeof(float))&&!memcmp(&a,&b,sizeof a));
}
/* All reachable positive send-grid values, split and crossing blocks,
 * incomplete dry ramp, and exact quiet/deadline boundary. */
static void initial_send_grid(unsigned taps)
{
    F(_init)(&a);
#if SPRING_TEST_HYBRID
    assert(F(_bind_ir)(&a,FX_SPRING_TANK,ir,taps));
#else
    (void)taps;
#endif
    assert(F(_set)(&a,FX_ENABLE,1));
    float warm[128]={.03125f};
    assert(F(_process_mono)(&a,warm,128)==1);
    assert(F(_set)(&a,FX_ENABLE,0));
    assert(a.tail.excited&&!a.tail.forced&&a.tail.wet==1.f);
    fade_base=a;
    const unsigned limit=12u*FX_SAMPLE_RATE;
    float l[FX_FADE_FRAMES+5u],r[FX_FADE_FRAMES+5u];
    float x[FX_FADE_FRAMES+5u],y[FX_FADE_FRAMES+5u];
    for(unsigned k=1;k<=FX_FADE_FRAMES;k++){
        a=fade_base;a.tail.send=(float)k/FX_FADE_FRAMES;
        a.tail.dry=k&1u?1.f:.25f;
        a.released=k%3u==0?limit-1u:0u;
        unsigned start=a.released,n=k+5u;b=a;
        for(unsigned i=0;i<n;i++){
            l[i]=x[i]=(i&1u)?-.125f:-0.f;
            r[i]=y[i]=(i&1u)?0.f:.25f;
        }
        /* Vary whether the first block ends one sample before the zero
         * crossing or spans both the fade and release. */
        unsigned split=(k&2u)&&k>1u?k-1u:0u;
        if(split){
            assert(F(_process)(&a,(fx_block){l,r,split})==1);
            assert(a.tail.send==1.f/FX_FADE_FRAMES&&a.released==start);
        }
        assert(F(_process)(&a,(fx_block){l+split,r+split,n-split})==1);
        for(unsigned i=0;i<n;i++){
            assert(F(_process)(&b,(fx_block){x+i,y+i,1})==1);
            if(i<k-1u)assert(b.tail.send>0.f&&b.released==start&&b.tail.wet==1.f);
            if(i==k-1u){
                assert(b.tail.send==0.f&&b.released==start+1u&&b.tail.wet==1.f);
                if(start==limit-1u)assert(b.tail.forced);
            }
            if(i==k&&start==limit-1u)assert(b.tail.wet==127.f/128.f);
        }
        assert(!memcmp(l,x,n*sizeof(float))&&!memcmp(r,y,n*sizeof(float)));
        assert(!memcmp(&a,&b,sizeof a));
        assert(a.released==start+(start==limit-1u?1u:6u));
    }
    /* Zero wet history with a test-only excited flag and a quiet counter
     * one sample short of retirement. Force on the exact zero-send sample. */
    F(_init)(&a);
#if SPRING_TEST_HYBRID
    assert(F(_bind_ir)(&a,FX_SPRING_TANK,ir,taps));
#endif
    a.tail.excited=1;a.tail.send=1.f/128.f;a.tail.wet=1.f;
    a.tail.quiet=FX_SAMPLE_RATE/2u-1u;a.released=10u;b=a;
    l[0]=l[1]=x[0]=x[1]=0.f;
    assert(F(_process_mono)(&a,l,2)==1);
    assert(F(_process_mono)(&b,x,1)==1);
    assert(b.tail.forced&&b.tail.quiet==FX_SAMPLE_RATE/2u&&b.released==11u&&b.tail.wet==1.f);
    assert(F(_process_mono)(&b,x+1,1)==1);
    assert(b.tail.wet==127.f/128.f&&b.released==12u);
    assert(!memcmp(l,x,2u*sizeof(float))&&!memcmp(&a,&b,sizeof a));
}
static void scenario(unsigned taps)
{
    F(_init)(&a);F(_init)(&b);rng=123u;processed=0;
#if SPRING_TEST_HYBRID
    assert(F(_bind_ir)(&a,FX_SPRING_TANK,ir,taps));
    assert(F(_bind_ir)(&b,FX_SPRING_TANK,ir,taps));
    old_init(1,ir,taps);
#else
    old_init(0,0,0);
#endif
    param(FX_SPRING_DECAY,127);param(FX_ENABLE,1);
    run(10,0);run(800,1); /* steady send, including unexcited startup */
    param(FX_SPRING_MIX,127);param(FX_SPRING_DWELL,100);
    param(FX_SPRING_TONE,0);param(FX_SPRING_DRIP,37);param(FX_SPRING_TAIL_LEVEL,99);
    run(500,1); /* smoothing, then rounded fixed points */
    param(FX_SPRING_MIX,0);param(FX_SPRING_DWELL,0);
    run(600,1); /* moving towards zero may never settle */
    param(FX_SPRING_MIX,32);param(FX_SPRING_DWELL,64);
    param(FX_SPRING_TONE,100);param(FX_SPRING_DRIP,16);param(FX_SPRING_TAIL_LEVEL,127);
    param(FX_SPRING_DECAY,64);run(800,1);
    param(FX_ENABLE,0);run(5,1);param(FX_ENABLE,1);run(100,1);
    param(FX_ENABLE,0);run(20,1); /* release with nonzero dry input */
    param(FX_TAILS,0);run(10,1);assert(!F(_active)(&a));
    param(FX_TAILS,1);param(FX_ENABLE,1);run(100,1);
    param(FX_ENABLE,0);
    for(unsigned j=0;j<20000&&F(_active)(&a);j++)run(1,0);
    assert(!F(_active)(&a));run(4,1);
    param(FX_ENABLE,1);run(5,0);param(FX_ENABLE,0);run(10,0); /* unexcited off */
    assert(!F(_active)(&a));
    param(FX_ENABLE,1);run(20,1);
    limit_boundary(taps);final_fade_grid(taps);initial_send_grid(taps);
    printf("Spring lifecycle taps=%u frames=%u exact PASS (plus deadline and both fade grids)\n",taps,processed);
}
int main(void)
{
#if SPRING_TEST_HYBRID
    for(unsigned i=0;i<2048;i++)ir[i]=.01f/(float)(i+1u);
    const unsigned ns[]={1,1024,1536,2048};
    for(unsigned i=0;i<sizeof ns/sizeof ns[0];i++)scenario(ns[i]);
#else
    scenario(0);
#endif
    return 0;
}
