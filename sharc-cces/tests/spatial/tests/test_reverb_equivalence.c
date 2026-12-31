/* Independently linked family vs frozen original. No production oracle dependency. */
#include FX_TEST_HEADER
#include "reference/oracle_reverb.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define CAT0(a,b) a##b
#define CAT(a,b) CAT0(a,b)
#define STATE CAT(fx_,FX_TEST_MODULE)
#define INIT_IMPL CAT(STATE,_init)
#define VOICE_WORDS CAT(STATE,_voice_words)
#define INIT(s) host_init(s)
#define RESET CAT(STATE,_reset)
#define SET CAT(STATE,_set)
#define PROCESS CAT(STATE,_process)
static STATE actual;
static float storage[2u*VOICE_WORDS];
static void host_init(STATE *s){assert(INIT_IMPL(s,storage,storage+VOICE_WORDS,VOICE_WORDS));}

static oracle_reverb expected;
enum {N=97};
static float l[N],r[N],ol[N],orr[N];
static unsigned rng=1;
static float noise(void){rng=1664525u*rng+1013904223u;return (float)((int)(rng>>16)-32768)*(1.f/262144.f);}
static void param(unsigned p,unsigned v){int a=SET(&actual,p,v),b=oracle_reverb_set(&expected,p,v);assert(a==b&&a==1);}
static void reject(unsigned p,unsigned v){assert(!SET(&actual,p,v));assert(!oracle_reverb_set(&expected,p,v));}
static void compare(unsigned frames,unsigned signal){
    unsigned n=0;
    while(n<frames){
        unsigned count=frames-n<N?frames-n:N;
        for(unsigned i=0;i<count;i++){
            unsigned t=n+i;
            l[i]=signal==1?(t==0?.5f:0.f):signal==2?noise():signal==3?.1f*sinf(t*.137f):0.f;
            r[i]=signal==1?l[i]:signal==2?noise():signal==3?.08f*cosf(t*.087f):0.f;
        }
        memcpy(ol,l,count*sizeof(float));memcpy(orr,r,count*sizeof(float));
        int a=PROCESS(&actual,(fx_block){l,r,count});
        int b=oracle_reverb_process(&expected,(fx_block){ol,orr,count});
        assert(a==b);
        for(unsigned i=0;i<count;i++){
            assert(isfinite(l[i])&&isfinite(r[i]));
            if(memcmp(l+i,ol+i,sizeof(float))||memcmp(r+i,orr+i,sizeof(float))){
                fprintf(stderr,"mismatch at %u: L %.9g %.9g R %.9g %.9g\n",n+i,l[i],ol[i],r[i],orr[i]);assert(0);
            }
        }
        n+=count;
    }
}
int main(void){
    const unsigned sizes[]={0,55,127};
    for(unsigned mode=FX_TEST_FIRST_MODE;mode<=FX_TEST_LAST_MODE;mode++){
        for(unsigned s=0;s<3;s++){
            INIT(&actual);oracle_reverb_init(&expected);
            assert(!SET(&actual,1,7));
            param(1,mode);param(3,sizes[s]);param(0,127);
            param(2,30+20*s);param(4,20+35*s);param(9,s==2?127:s==1?17:0);
            param(FX_ENABLE,1);compare(257,0);compare(s==2?420000u:96000u,1);
            param(0,72);param(2,65);param(4,41);param(5,35);param(6,12);param(7,95);param(8,33);
            compare(17011,2);compare(8191,3);
            param(9,s==0?17:0);reject(9,65);compare(8191,2);
            param(FX_TAILS,0);compare(513,0);
            param(9,65);compare(513,3);param(FX_ENABLE,0);compare(513,0);
            RESET(&actual);oracle_reverb_reset(&expected);compare(99,2);
            printf("oracle exact mode=%u size=%u\n",mode,sizes[s]);
        }
    }
#if FX_TEST_FIRST_MODE != FX_TEST_LAST_MODE
    INIT(&actual);oracle_reverb_init(&expected);param(1,FX_TEST_FIRST_MODE);param(FX_ENABLE,1);
    compare(4097,2);param(1,FX_TEST_LAST_MODE);compare(32769,2);
    param(FX_TAILS,0);compare(513,0);
#endif
    return 0;
}
