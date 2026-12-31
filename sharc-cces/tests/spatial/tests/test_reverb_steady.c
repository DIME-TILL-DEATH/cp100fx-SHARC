/* Full-state differential between block fast path and one-sample general path. */
#include FX_TEST_HEADER
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define CAT0(a,b) a##b
#define CAT(a,b) CAT0(a,b)
#define STATE CAT(fx_,FX_TEST_MODULE)
#define INIT CAT(STATE,_init)
#define SET CAT(STATE,_set)
#define PROCESS CAT(STATE,_process)
static STATE a,b;
#define WORDS CAT(STATE,_voice_words)
static float ra[2][WORDS],rb[2][WORDS];
static uint32_t rng=1;
static float sample(void)
{
    rng=1664525u*rng+1013904223u;
    return (rng&15u)==0?-0.f:((int)(rng>>16)-32768)*(1.f/262144.f);
}
static void param(unsigned p,unsigned v){assert(SET(&a,p,v)&&SET(&b,p,v));}
static void blocks(unsigned n)
{
    float l[65],r[65],x[65],y[65];
    for(unsigned j=0;j<n;j++){
        unsigned count=1u+j%65u;
        for(unsigned i=0;i<count;i++){l[i]=x[i]=sample();r[i]=y[i]=sample();}
        assert(PROCESS(&a,(fx_block){l,r,count})==1);
        for(unsigned i=0;i<count;i++)assert(PROCESS(&b,(fx_block){x+i,y+i,1})==1);
        assert(!memcmp(l,x,count*sizeof(float))&&!memcmp(r,y,count*sizeof(float)));
    }
    assert(!memcmp(ra,rb,sizeof ra));
    STATE copy=b;
    for(unsigned i=0u;i<2u;++i){
        copy.voice[i].core.ring=a.voice[i].core.ring;
        copy.voice[i].pre.ring=a.voice[i].pre.ring;
    }
    assert(!memcmp(&a,&copy,sizeof a));
}
int main(void)
{
    for(unsigned mode=FX_TEST_FIRST_MODE;mode<=FX_TEST_LAST_MODE;mode++){
        memset(ra,0,sizeof ra);memset(rb,0,sizeof rb);
        assert(INIT(&a,ra[0],ra[1],WORDS)&&INIT(&b,rb[0],rb[1],WORDS));param(1,mode);param(3,0);param(FX_ENABLE,1);
        blocks(1024);
        param(0,96);param(2,90);param(4,100);param(5,12);param(6,47);param(7,101);param(8,24);
        blocks(2048);
        param(9,17);blocks(1024);param(FX_TAILS,0);blocks(16);
        param(FX_TAILS,1);param(FX_ENABLE,0);blocks(8);param(FX_ENABLE,1);blocks(1024);
        printf("steady/block full-state PASS mode=%u\n",mode);
    }
    return 0;
}
