/* Independent module test; optional frozen 48k oracle is linked separately. */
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
#ifdef SPRING_TEST_ORACLE
/* Frozen oracle has overlapping enum names, so bridge via an isolated TU. */
void old_init(unsigned mode,const float *ir,unsigned n);
void old_set(unsigned p,unsigned v);
void old_process(float *l,float *r,unsigned n);
#endif
static T a,b,c;
#if SPRING_TEST_HYBRID
static float ir[2048],bad[]={NAN};
#endif
int main(void){
    F(_init)(&a);
    assert(!F(_active)(&a));
#if SPRING_TEST_HYBRID
    assert(!F(_set)(&a,FX_ENABLE,1));
    assert(!F(_bind_ir)(&a,FX_SPRING_TYPE_COUNT,ir,1));
    assert(!F(_bind_ir)(&a,FX_SPRING_TANK,bad,1));
    assert(!F(_set)(&a,FX_TYPE,FX_SPRING_PEDAL));
    ir[241]=.25f;ir[511]=-.13f;ir[1001]=.07f;
    assert(F(_bind_ir)(&a,FX_SPRING_TANK,ir,1536));
    assert(F(_bind_ir)(&a,FX_SPRING_ECHO,ir,2048));
    assert(F(_set)(&a,FX_TYPE,FX_SPRING_ECHO));
    assert(F(_set)(&a,FX_TYPE,FX_SPRING_TANK));
#else
    assert(!F(_set)(&a,FX_TYPE,1));
#endif
    float l[32]={.3f},r[32]={-.5f},x[32],y[32];
    assert(F(_process)(&a,(fx_block){l,r,32})==0&&l[0]==.3f&&r[0]==-.5f);
    assert(F(_process)(&a,(fx_block){l,l,32})==-1);
    assert(F(_process_mono)(&a,0,32)==-1);
    assert(F(_set)(&a,FX_SPRING_MIX,127)&&F(_set)(&a,FX_SPRING_DECAY,127));
    assert(F(_set)(&a,FX_ENABLE,1));
#if SPRING_TEST_HYBRID
    assert(!F(_bind_ir)(&a,FX_SPRING_TANK,ir,1024));
    assert(!F(_set)(&a,FX_TYPE,FX_SPRING_ECHO));
#endif
    b=c=a;
#ifdef SPRING_TEST_ORACLE
#if SPRING_TEST_HYBRID
    old_init(1,ir,1536);
#else
    old_init(0,0,0);
#endif
    old_set(FX_SPRING_MIX,127);old_set(FX_SPRING_DECAY,127);old_set(FX_ENABLE,1);
#endif
    unsigned rng=123;double energy=0,late=0;
    for(unsigned j=0;j<12000;j++){
        for(unsigned i=0;i<32;i++){
            rng=1664525u*rng+1013904223u;
            l[i]=j<150?((int)(rng>>16)-32768)*(1.f/32768.f):0.f;
            r[i]=j<150?.37f:0.f;x[i]=y[i]=l[i];
        }
        if(j==150){
            assert(F(_set)(&a,FX_SPRING_DECAY,64)&&F(_set)(&b,FX_SPRING_DECAY,64)&&F(_set)(&c,FX_SPRING_DECAY,64));
#ifdef SPRING_TEST_ORACLE
            old_set(FX_SPRING_DECAY,64);
#endif
        }
#ifdef SPRING_TEST_ORACLE
        float ol[32],orr[32];memcpy(ol,l,sizeof l);memcpy(orr,r,sizeof r);old_process(ol,orr,32);
#endif
        assert(F(_process)(&a,(fx_block){l,r,32})==1);
        assert(F(_process_mono)(&b,x,32)==1);
        for(unsigned i=0;i<32;i++)assert(F(_process_mono)(&c,y+i,1)==1);
        for(unsigned i=0;i<32;i++){
            assert(isfinite(l[i])&&isfinite(r[i])&&l[i]==x[i]&&x[i]==y[i]);
            if(j>=4)assert(l[i]==r[i]);
            energy+=(double)l[i]*l[i];if(j>=10500)late+=(double)l[i]*l[i];
        }
#ifdef SPRING_TEST_ORACLE
        assert(!memcmp(l,ol,sizeof l)&&!memcmp(r,orr,sizeof r));
#endif
    }
    assert(energy>0&&late<energy*.00001);
    assert(F(_set)(&a,FX_ENABLE,0));
    for(unsigned j=0;j<20000&&F(_active)(&a);j++){memset(l,0,sizeof l);F(_process_mono)(&a,l,32);}
    assert(!F(_active)(&a));
    assert(F(_set)(&a,FX_ENABLE,1));
    for(unsigned j=0;j<300;j++){memset(l,0,sizeof l);F(_process_mono)(&a,l,32);for(unsigned i=0;i<32;i++)assert(l[i]==0.f);}
    assert(F(_set)(&a,FX_TAILS,0)&&F(_set)(&a,FX_ENABLE,0));
    for(unsigned j=0;j<4;j++)F(_process_mono)(&a,l,32);
    assert(!F(_active)(&a));
#if SPRING_TEST_HYBRID
    assert(F(_set)(&a,FX_TYPE,FX_SPRING_ECHO));
    assert(F(_bind_ir)(&a,FX_SPRING_ECHO,0,0));
    assert(!F(_set)(&a,FX_ENABLE,1));
    assert(F(_set)(&a,FX_TYPE,FX_SPRING_TANK));
#endif
    printf("Spring split hybrid=%d bytes=%zu PASS\n",SPRING_TEST_HYBRID,sizeof a);
    return 0;
}
