/* Continuous Size control: no second voice, no large clear in process. */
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
#define SET CAT(STATE,_set)
#define PROCESS CAT(STATE,_process)
#define SERVICE CAT(STATE,_service_size)
#define ACTIVE CAT(STATE,_active)
static STATE a;
#ifndef FX_TEST_LEGACY_SPRING_SIZE
static STATE b;
#endif
static float storage[2][2u*VOICE_WORDS];
static void host_init(STATE *s){unsigned i=s==&a?0u:1u;assert(INIT_IMPL(s,storage[i],storage[i]+VOICE_WORDS,VOICE_WORDS));}
static void block(STATE *s,float *l,float *r,unsigned n){assert(PROCESS(s,(fx_block){l,r,n})>=0);}
static void excite(STATE *s){
    float l[32],r[32];
    for(unsigned j=0;j<4096;j++){
        for(unsigned i=0;i<32;i++){l[i]=.17f*sinf((float)(j*32+i)*.071f);r[i]=.11f*cosf((float)(j*32+i)*.103f);}
        block(s,l,r,32);
    }
}
static void setup(STATE *s,unsigned mode){INIT(s);assert(SET(s,1,mode)&&SET(s,0,96)&&SET(s,FX_ENABLE,1));excite(s);}
int main(void){
    for(unsigned mode=FX_TEST_FIRST_MODE;mode<=FX_TEST_LAST_MODE;mode++){
        setup(&a,mode);const unsigned voice=a.active;
#ifdef FX_TEST_LEGACY_SPRING_SIZE
        const unsigned cursor=a.voice[voice].core.cursor;
        const float initial=a.voice[voice].live.size_gain;
        for(unsigned v=0;v<=127;v++)assert(SET(&a,3,v));
        assert(a.active==voice&&a.retiring==2u&&a.voice[voice].core.cursor==cursor);
        assert(a.voice[voice].live.size_gain==initial&&a.voice[voice].target.size_gain>initial);
        float l[32]={0},r[32]={0};block(&a,l,r,32);
        assert(a.voice[voice].live.size_gain>initial&&a.voice[voice].live.size_gain<a.voice[voice].target.size_gain);
        assert(SERVICE(&a)==0);
#else
        setup(&b,mode);
        const float dry=a.voice[voice].tail.dry;
        assert(dry>0&&dry<1);
        assert(SET(&a,3,80));assert(SERVICE(&a)==0);
        /* Requests arriving while fading or fully muted are coalesced. */
        for(unsigned j=0;j<FX_FADE_FRAMES;j++){
            float l=.25f,r=-.13f,ol=l,orr=r;
            assert(SET(&a,3,j&127u));
            block(&a,&l,&r,1);block(&b,&ol,&orr,1);
            float g=(float)(FX_FADE_FRAMES-j-1u)/FX_FADE_FRAMES;
            assert(fabsf(l-(.25f*dry+(ol-.25f*dry)*g))<2.e-6f);
            assert(fabsf(r-(-.13f*dry+(orr+.13f*dry)*g))<2.e-6f);
            assert(a.active==voice&&a.retiring==2u);
            if(j+1u<FX_FADE_FRAMES)assert(SERVICE(&a)==0);
        }
        assert(a.resize.phase==FX_RV_RESIZE_READY&&ACTIVE(&a));
        assert(SET(&a,3,61)&&SET(&a,3,75)&&!SET(&a,3,128));
        for(unsigned j=0;j<7;j++){float l=.25f,r=-.13f;block(&a,&l,&r,1);assert(l==.25f*dry&&r==-.13f*dry);}
        assert(SERVICE(&a)==1&&a.raw[3]==75&&a.active==voice&&a.retiring==2u);
        assert(a.voice[voice].tail.wet==0.f&&a.voice[voice].tail.dry==dry&&SERVICE(&a)==0);
        float l=.25f,r=-.13f;block(&a,&l,&r,1);assert(a.voice[voice].tail.wet==1.f/FX_FADE_FRAMES);
        /* Explicit disable while muted: dry returns gradually to unity, not at service. */
        assert(SET(&a,3,32)&&SET(&a,FX_ENABLE,0));
        for(unsigned j=0;j<FX_FADE_FRAMES;j++){l=.25f;r=-.13f;block(&a,&l,&r,1);}
        assert(SERVICE(&a)==1&&a.raw[3]==32&&!a.enabled);
        float prev=dry;
        for(unsigned j=0;j<FX_FADE_FRAMES;j++){
            l=.25f;r=-.13f;block(&a,&l,&r,1);assert(l>=.25f*prev&&l<=.25f);prev=l*4.f;
        }
        assert(!ACTIVE(&a)&&a.retiring==2u);
#endif
        printf("Size transaction PASS mode=%u\n",mode);
    }
    return 0;
}
