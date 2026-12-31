#include FX_TEST_HEADER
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
#define STR0(x) #x
#define STR(x) STR0(x)
static STATE a,b,c;
static float storage[3][2u*VOICE_WORDS];
static void host_init(STATE *s){unsigned i=s==&a?0u:s==&b?1u:2u;assert(INIT_IMPL(s,storage[i],storage[i]+VOICE_WORDS,VOICE_WORDS));}

enum {N=97};
static float x[N],y[N],l[N],r[N],ll[N],rr[N],other_l[N],other_r[N];
static fx_block block(float *a,float *b,unsigned n){return (fx_block){a,b,n};}
static void input(unsigned index)
{
    for(unsigned i=0;i<N;i++){
        x[i]=.06f*sinf((float)(index*N+i)*.137f);
        y[i]=.04f*cosf((float)(index*N+i)*.09f);
    }
}
static void prepare(STATE *s)
{
#ifdef FX_TEST_CABINET
    const float ir[]={.5f,.2f,-.1f};
    assert(fx_cabinet_stage(s,ir,3)&&fx_cabinet_commit(s));
#endif
#ifdef FX_TEST_DELAY
    assert(SET(s,FX_TIME_MS,10));
#endif
    assert(SET(s,FX_ENABLE,1));
}
static void isolation(void)
{
    INIT(&a);INIT(&b);INIT(&c);
    input(0);memcpy(l,x,sizeof l);memcpy(r,y,sizeof r);
    assert(PROCESS(&a,block(l,r,N))==0);
    assert(!memcmp(l,x,sizeof l)&&!memcmp(r,y,sizeof r));
    prepare(&a);prepare(&b);prepare(&c);
    assert(!SET(&a,0xffffffffu,0));assert(!SET(&a,FX_ENABLE,2));
    for(unsigned j=0;j<90;j++){
        input(j);memcpy(l,x,sizeof l);memcpy(r,y,sizeof r);
        memcpy(ll,x,sizeof ll);memcpy(rr,y,sizeof rr);
        for(unsigned i=0;i<N;i++){other_l[i]=.3f*x[i];other_r[i]=-.4f*y[i];}
        assert(PROCESS(&a,block(l,r,N))>0);
        assert(PROCESS(&c,block(other_l,other_r,N))>0);
        assert(PROCESS(&b,block(ll,rr,11))>0);
        assert(PROCESS(&b,block(ll+11,rr+11,33))>0);
        assert(PROCESS(&b,block(ll+44,rr+44,N-44))>0);
        assert(!memcmp(l,ll,sizeof l)&&!memcmp(r,rr,sizeof r));
        for(unsigned i=0;i<N;i++)assert(isfinite(l[i])&&isfinite(r[i]));
    }
    (void)SET(&a,FX_TAILS,0);assert(SET(&a,FX_ENABLE,0));
    for(unsigned j=0;j<4;j++){memcpy(l,x,sizeof l);memcpy(r,y,sizeof r);(void)PROCESS(&a,block(l,r,N));}
    memcpy(l,x,sizeof l);memcpy(r,y,sizeof r);assert(PROCESS(&a,block(l,r,N))==0);
    assert(!memcmp(l,x,sizeof l)&&!memcmp(r,y,sizeof r));
    RESET(&b);RESET(&c);
    assert(PROCESS(&a,block(0,r,N))<0);
}
#if defined(FX_TEST_DELAY) || defined(FX_TEST_REVERB_FAMILY) || defined(FX_TEST_EARLY_REFLECTIONS)
static unsigned impulse(unsigned blocks)
{
    unsigned hits=0;
    for(unsigned j=0;j<blocks;j++){
        memset(l,0,sizeof l);memset(r,0,sizeof r);
        assert(PROCESS(&a,block(l,r,N))>=0);
        for(unsigned i=0;i<N;i++){assert(isfinite(l[i])&&isfinite(r[i]));hits+=(fabsf(l[i])+fabsf(r[i])>1.e-7f);}
    }
    return hits;
}
static void tails(void)
{
    INIT(&a);
    assert(SET(&a,0,127));assert(SET(&a,FX_TAILS,1));
#ifdef FX_TEST_DELAY
    assert(SET(&a,FX_TIME_MS,100));assert(SET(&a,7,0));assert(SET(&a,1,80));
#endif
    assert(SET(&a,FX_ENABLE,1));(void)impulse(2);
    memset(l,0,sizeof l);memset(r,0,sizeof r);l[0]=r[0]=.5f;
    PROCESS(&a,block(l,r,N));assert(SET(&a,FX_ENABLE,0));
    assert(impulse(220)>0);
    assert(SET(&a,FX_ENABLE,1));(void)impulse(2);
#ifdef FX_TEST_DELAY
    assert(SET(&a,FX_TIME_MS,150));(void)impulse(12);
    assert(SET(&a,10,1));assert(!SET(&a,FX_TIME_MS,200));
    assert(SET(&a,FX_TAILS,0));(void)impulse(4);
    assert(SET(&a,FX_TIME_MS,200));(void)impulse(4);
#elif defined(FX_TEST_REVERB_FAMILY)
    assert(SET(&a,2,70));assert(SET(&a,4,50));
    assert(SET(&a,9,65));assert(!SET(&a,9,100));
    assert(SET(&a,FX_TAILS,0));(void)impulse(4);
    assert(SET(&a,9,100));(void)impulse(4);
#else
    assert(SET(&a,1,100));assert(!SET(&a,1,90));
    assert(SET(&a,FX_TAILS,0));(void)impulse(4);
    assert(SET(&a,1,90));(void)impulse(4);
#endif
    assert(SET(&a,FX_TAILS,0)&&SET(&a,FX_ENABLE,0));
    (void)impulse(4);
    memset(l,0,sizeof l);memset(r,0,sizeof r);assert(PROCESS(&a,block(l,r,N))==0);
}
#endif
#ifdef FX_TEST_DELAY
static void fixed_heads(void)
{
    static legacy_delay_state d;
    static float ring[LEGACY_DELAY_RING_WORDS];
    fx_delay_heads h;d.ring=ring;
    for(unsigned i=0;i<65536;i++)d.ring[i]=sinf(i*.001f);
    d.forward=3000;fx_delay_heads_init(&h,240,0);fx_delay_heads_request(&h,720,0);
    for(unsigned i=0;i<480;i++){
        float g=(i+1.f)/480.f;
        float old=d.ring[(d.forward-240)&65535u],next=d.ring[(d.forward-720)&65535u];
        legacy_rv_pair v=fx_delay_heads_read(&h,&d,0);
        assert(fabsf(v.a-(old+(next-old)*g))<1.e-7f);
        if(i==100)fx_delay_heads_request(&h,960,0);
        if(i<479)assert(h.from.period==240&&h.to.period==720);
        d.forward=(d.forward+1u)&65535u;
    }
    assert(h.from.period==720&&h.to.period==960&&h.remaining==480);
}
#endif
#ifdef FX_TEST_REVERB_FAMILY
static void modes(void)
{
    for(unsigned type=FX_TEST_FIRST_MODE;type<=FX_TEST_LAST_MODE;type++){
        INIT(&a);assert(SET(&a,0,127)&&SET(&a,1,type)&&SET(&a,FX_ENABLE,1));
        (void)impulse(2);memset(l,0,sizeof l);memset(r,0,sizeof r);l[0]=r[0]=.5f;
        PROCESS(&a,block(l,r,N));assert(impulse(220)>0);
    }
}
#endif
#ifdef FX_TEST_CABINET
static void ir(void)
{
    static float taps[8192];
    float half=.5f;
    INIT(&a);taps[0]=1;taps[4096]=.5f;taps[8191]=.25f;
    assert(!SET(&a,FX_ENABLE,1));
    assert(fx_cabinet_stage(&a,taps,8192)&&fx_cabinet_commit(&a)&&SET(&a,FX_ENABLE,1));
    for(unsigned j=0;j<2;j++){memset(l,0,sizeof l);memset(r,0,sizeof r);PROCESS(&a,block(l,r,N));}
    for(unsigned j=0;j<85;j++){
        memset(l,0,sizeof l);memset(r,0,sizeof r);if(!j){l[0]=.5f;r[0]=-.25f;}
        PROCESS(&a,block(l,r,N));
        for(unsigned i=0;i<N;i++){
            unsigned n=j*N+i;float t=n<8192?taps[n]:0;
            assert(l[i]==.5f*t&&r[i]==-.25f*t);
        }
    }
    /* Use simple one-tap banks for exact crossfade regression. */
    INIT(&a);assert(fx_cabinet_stage(&a,taps,1)&&fx_cabinet_commit(&a)&&SET(&a,FX_ENABLE,1));
    for(unsigned j=0;j<2;j++){for(unsigned i=0;i<N;i++){l[i]=.5f;r[i]=-.25f;}PROCESS(&a,block(l,r,N));}
    assert(fx_cabinet_stage(&a,&half,1)&&fx_cabinet_commit(&a));
    assert(!fx_cabinet_stage(&a,taps,1));
    for(unsigned j=0;j<2;j++){
        for(unsigned i=0;i<N;i++){l[i]=.5f;r[i]=-.25f;}
        PROCESS(&a,block(l,r,N));
        for(unsigned i=0;i<N;i++){
            unsigned n=j*N+i+1;float g=fminf(1.f,(float)n/128.f);
            assert(l[i]==.5f-.25f*g&&r[i]==-.25f+.125f*g);
        }
    }
    assert(fx_cabinet_stage(&a,taps,1));
}
#endif
#ifdef FX_TEST_CHORUS
static void modes(void)
{
    for(unsigned type=0;type<6;type++){
        INIT(&a);assert(SET(&a,4,type)&&SET(&a,FX_ENABLE,1));
        for(unsigned j=0;j<80;j++){input(j);memcpy(l,x,sizeof l);memcpy(r,y,sizeof r);
            PROCESS(&a,block(l,r,N));for(unsigned i=0;i<N;i++)assert(isfinite(l[i])&&isfinite(r[i]));}
    }
}
#endif
static void single_voice(void)
{
    assert(INIT_IMPL(&a,storage[0],0,VOICE_WORDS));
    assert(!INIT_IMPL(&a,storage[0],storage[0],VOICE_WORDS));
    assert(!INIT_IMPL(&a,storage[0],0,VOICE_WORDS-1u));
    assert(SET(&a,FX_ENABLE,1));
    for(unsigned j=0;j<4;j++){input(j);memcpy(l,x,sizeof l);memcpy(r,y,sizeof r);assert(PROCESS(&a,block(l,r,N))>0);}
    const unsigned active=a.active;
#ifdef FX_TEST_DELAY
    const unsigned old=a.raw[10];
    assert(!SET(&a,10u,1u));assert(a.raw[10]==old);
    assert(SET(&a,FX_TIME_MS,200u)); /* ordinary heads share one ring */
#else
    const unsigned old=a.raw[9];
    assert(!SET(&a,9u,17u));assert(a.raw[9]==old);
#endif
    assert(a.active==active&&a.retiring==2u&&a.enabled);
    assert(SET(&a,FX_TAILS,0)&&SET(&a,FX_ENABLE,0));
    (void)impulse(4);assert(!CAT(STATE,_active)(&a));
}
int main(void)
{
    single_voice();
    isolation();
#if defined(FX_TEST_DELAY) || defined(FX_TEST_REVERB_FAMILY) || defined(FX_TEST_EARLY_REFLECTIONS)
    tails();
#endif
#ifdef FX_TEST_DELAY
    fixed_heads();
#endif
#if defined(FX_TEST_REVERB_FAMILY) || defined(FX_TEST_CHORUS)
    modes();
#endif
#ifdef FX_TEST_CABINET
    ir();
#endif
    printf("%s independently linked, instance isolation + block split PASS (state %lu bytes)\n",STR(FX_TEST_MODULE),(unsigned long)sizeof(STATE));
    return 0;
}
