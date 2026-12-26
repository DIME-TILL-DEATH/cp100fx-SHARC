/* Real chain and FX descriptors; deterministic no-model NAM stub. */
#include "../../source/dsp/dsp_chain.h"
#include "../../source/dsp/dsp_nam.h"
#include "../../source/dsp/effects/dsp_fx.h"
#include "../../source/audio/audio.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
volatile int cp100fx_nam_audio_status;
static unsigned nam_requests[3];
static int nam_init(void){cp100fx_nam_audio_status=0;memset(nam_requests,0,sizeof nam_requests);return 0;}
static int nam_reset(void){return 1;}
static int nam_needs(void){return 0;}
static int nam_process(cp100fx_dsp_block_t *b){(void)b;return 0;}
static int nam_set(unsigned p,unsigned v){if(p>2||v>1)return 0;nam_requests[p]=v;return 1;}
const cp100fx_dsp_module_t cp100fx_dsp_nam={
    CP100FX_DSP_MODULE_NAM,nam_init,nam_reset,nam_needs,nam_process,nam_set
};
static int il[32],ir[32],ol[32],orr[32];
static void block(void)
{cp100fx_dsp_chain_process(il,ir,ol,orr,32);}
static void constant(int l,int r)
{unsigned i;for(i=0;i<32;i++){il[i]=l;ir[i]=r;}}
static void dry(void)
{assert(!memcmp(il,ol,sizeof il)&&!memcmp(ir,orr,sizeof ir));}
#if CP100FX_FX_GATE
static void set(unsigned id,unsigned p,unsigned v)
{assert(cp100fx_dsp_set_parameter(id,p,v));}
static void run(unsigned n)
{while(n--){cp100fx_dsp_chain_service();block();}}
#if CP100FX_FX_SLOTS
static void enable(unsigned id)
{set(id,CP100FX_DSP_PARAM_ENABLE,1);run(4);assert(cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);}
#endif
static void disable(unsigned id)
{
    set(id,CP100FX_DSP_PARAM_ENABLE,0);run(4);
    assert(cp100fx_fx_status(id)==CP100FX_FX_OFF);block();dry();
}
static void gate(void)
{
    unsigned id=CP100FX_DSP_MODULE_GATE,i;
    set(id,CP100FX_FX_PARAM_WIRE(0),127);
    set(id,CP100FX_FX_PARAM_WIRE(1),0);
    set(id,CP100FX_FX_PARAM_WIRE(2),0);
    constant(167772,83886);
    block();dry(); /* request not yet published */
    set(id,CP100FX_DSP_PARAM_ENABLE,1);
    block();dry();assert(cp100fx_fx_status(id)==CP100FX_FX_OFF);
    cp100fx_dsp_chain_service();assert(cp100fx_fx_status(id)==CP100FX_FX_OFF);
    block();assert(cp100fx_fx_status(id)==CP100FX_FX_FADING);
    run(3);assert(cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
    assert(ol[31]==0&&orr[31]==0);
    constant(2097152,1048576);
    run(4);assert(ol[31]==il[31]&&orr[31]==ir[31]);
    for(i=0;i<32;i++)assert(ol[i]>=0&&orr[i]>=0);
    constant(167772,83886);run(256);
    assert(ol[31]==0&&orr[31]==0);
    /* Retrigger must not invert either channel. */
    constant(2097152,1048576);run(1);
    for(i=0;i<32;i++)assert(ol[i]>=0&&orr[i]>=0);
    assert(!cp100fx_dsp_set_parameter(id,16,128));
    disable(id);
}
#endif
#if CP100FX_FX_SLOTS
#include "../../source/dsp/effects/kernels/legacy_dsp_utils.h"
static void tone(unsigned index)
{
    unsigned i;for(i=0;i<32;i++){
        float t=(float)(index*32u+i)*.13f;
        il[i]=(int)(800000.f*sinf(t));ir[i]=(int)(400000.f*cosf(t));
    }
}
static void slots(void)
{
    unsigned k,j,i,id=CP100FX_DSP_MODULE_FX_PRE;
    float maxerr=0.f;
    for(i=0;i<65536u;i++){
        float expected=sinf((float)i*0x1.922148p-14f);
        maxerr=fmaxf(maxerr,fabsf(legacy_lfo_bipolar(i)-expected));
    }
    printf("Compact LFO max error %.9g\n",(double)maxerr);
    assert(maxerr<6.e-6f);
    for(k=CP100FX_FX_CM;k<=CP100FX_FX_EQ;k++){
        set(id,CP100FX_FX_PARAM_TYPE,k);
        constant(0,0);enable(id);
        #if !CP100FX_FX_HOST_EXTENDED
        assert(!cp100fx_dsp_set_parameter(id,CP100FX_FX_PARAM_TYPE,k));
        #endif
        for(j=0;j<64;j++){
            tone(j);run(1);
            for(i=0;i<32;i++)assert(ol[i]>=-8388608&&ol[i]<=8388607);
        }
        assert(cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
        /* Parameter request while playing; slot selection itself is OFF-only. */
        set(id,CP100FX_FX_SLOT_PARAM(k,0),k==CP100FX_FX_EQ?20u:40u);
        run(2);assert(cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
        disable(id);
    }
    id=CP100FX_DSP_MODULE_FX_POST;
    set(id,CP100FX_FX_PARAM_TYPE,CP100FX_FX_CH);
    for(k=0;k<6;k++){
        set(id,CP100FX_FX_SLOT_PARAM(CP100FX_FX_CH,4),k);
        constant(0,0);enable(id);
        for(j=0;j<96;j++){tone(j);run(1);}
        assert(cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
        disable(id);
    }
    set(CP100FX_DSP_MODULE_FX_PRE,CP100FX_FX_PARAM_TYPE,CP100FX_FX_PH);
    set(CP100FX_DSP_MODULE_FX_POST,CP100FX_FX_PARAM_TYPE,CP100FX_FX_FL);
    constant(0,0);enable(CP100FX_DSP_MODULE_FX_PRE);enable(CP100FX_DSP_MODULE_FX_POST);
    tone(0);run(8);
    assert(cp100fx_fx_status(CP100FX_DSP_MODULE_FX_PRE)==CP100FX_FX_ACTIVE);
    assert(cp100fx_fx_status(CP100FX_DSP_MODULE_FX_POST)==CP100FX_FX_ACTIVE);
    set(CP100FX_DSP_MODULE_FX_PRE,CP100FX_DSP_PARAM_ENABLE,0);
    set(CP100FX_DSP_MODULE_FX_POST,CP100FX_DSP_PARAM_ENABLE,0);
    run(4);block();dry();
    /* Fault is atomic: descriptor leaves the entire input block unchanged. */
    {
        float l[32]={0},r[32]={0};
        cp100fx_dsp_block_t b={l,r,32};
        set(CP100FX_DSP_MODULE_FX_PRE,CP100FX_FX_PARAM_TYPE,CP100FX_FX_EQ);
        constant(0,0);enable(CP100FX_DSP_MODULE_FX_PRE);
        l[15]=NAN;l[0]=.25f;r[0]=-.5f;
        assert(cp100fx_dsp_fx_pre.process(&b)<0);
        assert(l[0]==.25f&&r[0]==-.5f&&isnan(l[15]));
        assert(cp100fx_fx_status(CP100FX_DSP_MODULE_FX_PRE)==CP100FX_FX_FAULT);
        assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX_PRE,0,1));
        cp100fx_dsp_chain_init(); /* exclusive host context only */
    }
}
#endif
#if CP100FX_FX_HOST_EXTENDED
#include "../../source/dsp/effects/fx_delay_xfade.h"
#include "../../source/dsp/effects/kernels/legacy_reverb.h"
/* Independent dense layout oracle from the earlier reconstruction. */
static float dense[16u*LEGACY_RVD_COMB_WORDS+8u*LEGACY_RVD_AP_WORDS];
static unsigned comb_pos[16],ap_pos[8];
static float hist[16];
static float dense_bank(const legacy_rvd_controls *c,unsigned ch,float x)
{
    float a=0;
    for(unsigned j=0;j<8;j++){
        unsigned i=8*ch+j,k=i*LEGACY_RVD_COMB_WORDS+comb_pos[i];
        float y=dense[k];a+=y;
        hist[i]=(1-c->damping)*(c->gain[i]*y)+c->damping*hist[i];
        dense[k]=hist[i]+x;
        if(++comb_pos[i]>=c->comb_len[i])comb_pos[i]=0;
    }
    for(unsigned j=0;j<4;j++){
        unsigned i=4*ch+j,k=16u*LEGACY_RVD_COMB_WORDS+i*LEGACY_RVD_AP_WORDS+ap_pos[i];
        float y=dense[k],u=a+.7f*y;dense[k]=u;a=y-.7f*u;
        if(++ap_pos[i]>=c->ap_len[i])ap_pos[i]=0;
    }
    return a;
}
static void compact_reverb(void)
{
    static legacy_rvd_state s;
    legacy_rvd_controls c={0};
    unsigned v,max=0;
    for(v=0;v<=127;v++){
        legacy_rvd_lengths(&c,legacy_rvd_scale(legacy_rvd_size_word(v)));
        assert(legacy_rvd_valid(&c));
        if(c.used_words>max)max=c.used_words;
    }
    assert(max==223948u);
    for(v=0;v<=128;v+=32){
        unsigned size=v>127?127:v;
        memset(&s,0,sizeof s);memset(dense,0,sizeof dense);
        memset(comb_pos,0,sizeof comb_pos);memset(ap_pos,0,sizeof ap_pos);memset(hist,0,sizeof hist);
        legacy_rvd_lengths(&c,legacy_rvd_scale(legacy_rvd_size_word(size)));
        legacy_rvd_gains(&c,100);c.damping=legacy_rvd_damping(70);
        for(unsigned n=0;n<40000;n++){
            float x=n==0?1.f:n<1024?.01f*sinf(n*.1f):0.f;
            assert(legacy_rvd_bank(&s,&c,0,x)==dense_bank(&c,0,x));
            assert(legacy_rvd_bank(&s,&c,1,-.5f*x)==dense_bank(&c,1,-.5f*x));
        }
        assert(!memcmp(s.comb_pos,comb_pos,sizeof comb_pos)&&!memcmp(s.ap_pos,ap_pos,sizeof ap_pos));
        assert(!memcmp(s.history,hist,sizeof hist));
    }
    printf("Packed RV max %u words, port %lu bytes, dense oracle PASS\n",
           max,(unsigned long)sizeof(legacy_rv_port));
}
static void delay_heads(void)
{
    static legacy_delay_state d;
    fx_delay_heads h;
    unsigned i;
    for(i=0;i<LEGACY_DELAY_RING_WORDS;i++)d.ring[i]=sinf((float)i*.001f);
    d.forward=3000;
    fx_delay_heads_init(&h,240,0);
    fx_delay_heads_request(&h,720,0);
    for(i=0;i<FX_DELAY_XFADE_TICKS;i++){
        float g=(float)(i+1)/FX_DELAY_XFADE_TICKS;
        float a=d.ring[(d.forward-240)&65535u];
        float b=d.ring[(d.forward-720)&65535u];
        legacy_rv_pair y=fx_delay_heads_read(&h,&d,0);
        assert(fabsf(y.a-(a+(b-a)*g))<1.e-7f&&y.b==0.f);
        if(i==100)fx_delay_heads_request(&h,960,0);
        if(i<FX_DELAY_XFADE_TICKS-1){assert(h.from.period==240&&h.to.period==720);}
        d.forward=(d.forward+1)&65535u;
    }
    assert(h.from.period==720&&h.to.period==960&&h.remaining==FX_DELAY_XFADE_TICKS);
    for(i=0;i<FX_DELAY_XFADE_TICKS;i++)(void)fx_delay_heads_read(&h,&d,0);
    assert(h.from.period==960&&!h.remaining);
    fx_delay_heads_init(&h,65520,0);d.forward=0;
    assert(fx_delay_heads_read(&h,&d,0).a==d.ring[16]);
}
static void tails(void)
{
    unsigned id=CP100FX_DSP_MODULE_SPATIAL,j,i,hits=0;
    cp100fx_dsp_chain_init();
    set(id,CP100FX_FX_PARAM_TAILS,1);
    set(id,CP100FX_FX_PARAM_TIME_MS,100);
    set(id,CP100FX_FX_SPATIAL_DELAY(0),100);
    set(id,CP100FX_FX_SPATIAL_DELAY(1),80);
    set(id,CP100FX_FX_SPATIAL_DELAY(7),0);
    set(id,CP100FX_FX_SPATIAL_ER_ENABLE,0);
    constant(0,0);enable(id);
    il[0]=ir[0]=2097152;run(1);constant(0,0);
    set(id,0,0);run(4);
    assert(cp100fx_fx_status(id)==CP100FX_FX_TAIL);
    /* Echo arrives well AFTER bypass ramp. */
    for(j=0;j<180;j++){run(1);for(i=0;i<32;i++)hits+=(ol[i]!=0||orr[i]!=0);}
    assert(hits>0&&cp100fx_fx_status(id)==CP100FX_FX_TAIL);
    /* Re-enable retains prior feedback history, without fresh excitation. */
    enable(id);hits=0;
    for(j=0;j<180;j++){run(1);for(i=0;i<32;i++)hits+=(ol[i]!=0||orr[i]!=0);}
    assert(hits>0);
    set(id,CP100FX_FX_PARAM_TIME_MS,150);run(32);
    assert(cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
    set(id,CP100FX_FX_PARAM_TYPE,CP100FX_FX_SPACE_RV);run(4);
    assert(cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
    /* Old delay tail remains audible after structural switch. */
    hits=0;for(j=0;j<240;j++){run(1);for(i=0;i<32;i++)hits+=(ol[i]!=0||orr[i]!=0);}
    assert(hits>0);
    /* Queue third topology while old Delay is retiring; explicit Tails
     * Off releases it, allowing the queued geometry to be prepared. */
    set(id,CP100FX_FX_PARAM_TYPE,CP100FX_FX_SPACE_DL_ER);
    run(1);set(id,CP100FX_FX_PARAM_TAILS,0);run(12);
    {
        cp100fx_dsp_preset_param probe={id,CP100FX_FX_SPATIAL_DELAY(0),100};
        assert(cp100fx_dsp_preset_submit(30,&probe,1));block();
        assert(cp100fx_dsp_preset_applied()==30);
    }
    disable(id);
    cp100fx_dsp_chain_init();
    /* Reverb with wet returns arriving after bypass. */
    set(id,CP100FX_FX_PARAM_TYPE,CP100FX_FX_SPACE_RV);
    set(id,CP100FX_FX_SPATIAL_RV(0),127);
    set(id,CP100FX_FX_PARAM_TAILS,1);
    constant(0,0);enable(id);il[0]=ir[0]=2097152;run(1);constant(0,0);
    set(id,0,0);run(4);
    assert(cp100fx_fx_status(id)==CP100FX_FX_TAIL);
    hits=0;for(j=0;j<512;j++){run(1);for(i=0;i<32;i++)hits+=(ol[i]!=0||orr[i]!=0);}
    assert(hits>0&&cp100fx_fx_status(id)==CP100FX_FX_TAIL);
    set(id,CP100FX_FX_PARAM_TAILS,0);run(4);assert(cp100fx_fx_status(id)==CP100FX_FX_OFF);
    cp100fx_dsp_chain_init();
}
static void spatial(void)
{
    unsigned id=CP100FX_DSP_MODULE_SPATIAL,k,j,i;
    unsigned long hits;
    set(id,CP100FX_FX_PARAM_TAILS,0);
    set(id,CP100FX_FX_PARAM_TIME_MS,10);
    set(id,CP100FX_FX_SPATIAL_DELAY(0),127);
    set(id,CP100FX_FX_SPATIAL_DELAY(1),0);
    set(id,CP100FX_FX_SPATIAL_ER_ENABLE,0);
    constant(0,0);enable(id);
    set(id,CP100FX_FX_PARAM_TIME_MS,11);
    il[0]=ir[0]=2097152;run(1);constant(0,0);
    hits=0;for(j=0;j<128;j++){run(1);for(i=0;i<32;i++)hits+=(ol[i]!=0||orr[i]!=0);}
    assert(hits>0&&cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
    disable(id);
    set(id,CP100FX_FX_SPATIAL_DELAY_ENABLE,0);
    set(id,CP100FX_FX_SPATIAL_ER_ENABLE,1);
    set(id,CP100FX_FX_SPATIAL_ER(0),127);
    enable(id);il[0]=ir[0]=2097152;run(1);constant(0,0);
    hits=0;for(j=0;j<256;j++){run(1);for(i=0;i<32;i++)hits+=(ol[i]!=0||orr[i]!=0);}
    assert(hits>0&&cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
    disable(id);
    set(id,CP100FX_FX_PARAM_TYPE,CP100FX_FX_SPACE_RV);
    set(id,CP100FX_FX_SPATIAL_RV(0),127);
    for(k=0;k<7;k++){
        set(id,CP100FX_FX_SPATIAL_RV(1),k);
        constant(0,0);enable(id);
        il[0]=ir[0]=2097152;run(1);constant(0,0);
        hits=0;for(j=0;j<512;j++){run(1);for(i=0;i<32;i++)hits+=(ol[i]!=0||orr[i]!=0);}
        printf("RV mode %u wet samples %lu\n",k,hits);fflush(stdout);
        assert(hits>0&&cp100fx_fx_status(id)==CP100FX_FX_ACTIVE);
        disable(id);
    }
}
static void resource_preset(void)
{
    const unsigned cab=CP100FX_DSP_MODULE_CABINET,pre=CP100FX_DSP_MODULE_FX_PRE;
    float one=1.f,half=.5f,quarter=.25f;
    unsigned token,stale,j,i;
    cp100fx_dsp_chain_init();constant(1048576,-524288);
    /* Stage first IR, no implicit activation. */
    token=cp100fx_fx_cabinet_stage(&one,1);assert(token);
    assert(!cp100fx_dsp_set_parameter(cab,0,1));
    {
        cp100fx_dsp_preset_param first[]={{cab,0,1},{cab,CP100FX_FX_PARAM_IR_TOKEN,token}};
        assert(cp100fx_dsp_preset_submit(20,first,2));
        assert(cp100fx_fx_status(cab)==CP100FX_FX_OFF);
        run(4);assert(cp100fx_dsp_preset_applied()==20&&cp100fx_fx_status(cab)==CP100FX_FX_ACTIVE);
        dry();
    }
    stale=cp100fx_fx_cabinet_stage(&quarter,1);assert(stale);
    token=cp100fx_fx_cabinet_stage(&half,1);assert(token&&token!=stale);
    {
        cp100fx_dsp_preset_param wrong={cab,CP100FX_FX_PARAM_IR_TOKEN,stale};
        cp100fx_dsp_preset_param next={cab,CP100FX_FX_PARAM_IR_TOKEN,token};
        assert(!cp100fx_dsp_preset_submit(21,&wrong,1));
        block();dry();
        assert(cp100fx_dsp_preset_submit(22,&next,1));
        assert(!cp100fx_fx_cabinet_stage(&quarter,1));
        for(j=0;j<4;j++){
            block();
            for(i=0;i<32;i++){
                unsigned n=j*32+i+1;
                /* Fixed taps, exact linear output crossfade. */
                assert(ol[i]==1048576-(int)(4096u*n));
                assert(orr[i]==-524288+(int)(2048u*n));
            }
            if(j<3)assert(!cp100fx_fx_cabinet_stage(&quarter,1));
        }
        assert(cp100fx_dsp_preset_applied()==22);
        block();assert(ol[31]==524288&&orr[31]==-262144);
        assert(cp100fx_fx_cabinet_stage(&quarter,1));
    }
    disable(cab);
    set(pre,CP100FX_FX_PARAM_TYPE,CP100FX_FX_EQ);
    constant(0,0);enable(pre);
    {
        cp100fx_dsp_preset_param swap[]={{pre,CP100FX_FX_PARAM_TYPE,CP100FX_FX_CH},
            {pre,CP100FX_FX_SLOT_PARAM(CP100FX_FX_CH,4),2}};
        assert(cp100fx_dsp_preset_submit(23,swap,2));
        tone(0);block();assert(cp100fx_dsp_preset_applied()==23);
        assert(!cp100fx_dsp_set_parameter(pre,CP100FX_FX_PARAM_TYPE,CP100FX_FX_PH));
        for(j=0;j<3;j++){tone(j+1);block();}
        assert(cp100fx_dsp_set_parameter(pre,CP100FX_FX_PARAM_TYPE,CP100FX_FX_PH));
        run(4);assert(cp100fx_fx_status(pre)==CP100FX_FX_ACTIVE);
        disable(pre);
    }
    cp100fx_dsp_chain_init();
    puts("Inactive IR and live slot resource transaction PASS");
}
static void extended(void)
{
    static float taps[8192];
    unsigned i,j,k,ids[]={CP100FX_DSP_MODULE_PREAMP,CP100FX_DSP_MODULE_POWER_AMP,
        CP100FX_DSP_MODULE_PRESENCE,CP100FX_DSP_MODULE_MASTER_EQ,CP100FX_DSP_MODULE_TREMOLO,CP100FX_DSP_MODULE_OUTPUT};
    for(k=0;k<sizeof ids/sizeof ids[0];k++){
        constant(0,0);enable(ids[k]);
        for(j=0;j<64;j++){tone(j);run(1);}
        assert(cp100fx_fx_status(ids[k])==CP100FX_FX_ACTIVE);
        disable(ids[k]);
    }
    set(CP100FX_DSP_MODULE_POWER_AMP,CP100FX_FX_PARAM_TYPE,2);
    constant(0,0);enable(CP100FX_DSP_MODULE_POWER_AMP);
    for(j=0;j<64;j++){tone(j);run(1);}
    assert(cp100fx_fx_status(CP100FX_DSP_MODULE_POWER_AMP)==CP100FX_FX_ACTIVE);
    disable(CP100FX_DSP_MODULE_POWER_AMP);
    assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_CABINET,0,1));
    taps[0]=1;taps[4096]=.5f;taps[8191]=.25f;
    assert(cp100fx_fx_cabinet_load(taps,8192));
    constant(0,0);enable(CP100FX_DSP_MODULE_CABINET);
    assert(!cp100fx_fx_cabinet_load(taps,8192));
    il[0]=1048576;ir[0]=-524288;
    for(j=0;j<257;j++){
        run(1);
        for(i=0;i<32;i++){
            unsigned n=j*32+i;float t=n<8192?taps[n]:0;
            assert(ol[i]==(int)(1048576.f*t));
            assert(orr[i]==(int)(-524288.f*t));
        }
        constant(0,0);
    }
    disable(CP100FX_DSP_MODULE_CABINET);
}
#endif
static void preset_test(void)
{
    cp100fx_dsp_preset_param nam={CP100FX_DSP_MODULE_NAM,CP100FX_DSP_PARAM_MONITOR,1};
    cp100fx_dsp_preset_param bad={CP100FX_DSP_MODULE_NAM,CP100FX_DSP_PARAM_ENABLE,1};
    cp100fx_dsp_chain_init();constant(1048576,-524288);
    assert(!cp100fx_dsp_preset_submit(1,&bad,1)); /* no loaded NAM */
    assert(cp100fx_dsp_preset_submit(2,&nam,1));
    assert(cp100fx_dsp_preset_pending()==2&&cp100fx_dsp_preset_applied()==0);
    assert(nam_requests[1]==0&&!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_NAM,1,0));
    cp100fx_dsp_chain_service();
    cp100fx_dsp_chain_process(il,ir,ol,orr,16); /* not a complete DMA block */
    assert(cp100fx_dsp_preset_pending()==2&&nam_requests[1]==0);
    block();assert(cp100fx_dsp_preset_applied()==2&&nam_requests[1]==1);
    assert(!cp100fx_dsp_preset_busy());
#if CP100FX_FX_SLOTS && CP100FX_FX_GATE
    {
        const unsigned g=CP100FX_DSP_MODULE_GATE,s=CP100FX_DSP_MODULE_FX_PRE;
        cp100fx_dsp_preset_param invalid[]={{g,16,127},{s,1,99}};
        cp100fx_dsp_preset_param valid[]={{g,0,1},{s,0,1},{g,16,127},
            {s,1,CP100FX_FX_EQ},{s,CP100FX_FX_SLOT_PARAM(CP100FX_FX_EQ,0),25},
            {CP100FX_DSP_MODULE_NAM,1,0}};
        constant(0,0);
        assert(!cp100fx_dsp_preset_submit(3,invalid,2));
        cp100fx_dsp_chain_service();block();
        assert(cp100fx_fx_status(g)==CP100FX_FX_OFF&&cp100fx_fx_status(s)==CP100FX_FX_OFF);
        assert(cp100fx_dsp_preset_submit(4,valid,sizeof valid/sizeof valid[0]));
        assert(cp100fx_fx_status(g)==CP100FX_FX_OFF&&cp100fx_fx_status(s)==CP100FX_FX_OFF);
        assert(!cp100fx_dsp_preset_submit(5,valid,sizeof valid/sizeof valid[0]));
        cp100fx_dsp_chain_service();
        block();
        assert(cp100fx_dsp_preset_applied()==4&&nam_requests[1]==0);
        assert(cp100fx_fx_status(g)==CP100FX_FX_FADING&&cp100fx_fx_status(s)==CP100FX_FX_FADING);
        run(3);assert(cp100fx_fx_status(g)==CP100FX_FX_ACTIVE&&cp100fx_fx_status(s)==CP100FX_FX_ACTIVE);
        /* Defer rejection after READY: NAM resource becomes faulty before
         * commit. Neither FX request is allowed to cross the barrier. */
        {
            cp100fx_dsp_preset_param reject[]={{g,0,0},{s,0,0},{CP100FX_DSP_MODULE_NAM,0,1}};
            cp100fx_nam_audio_status=2;
            assert(cp100fx_dsp_preset_submit(6,reject,3));
            cp100fx_nam_audio_status=-1;block();
            assert(cp100fx_dsp_preset_rejected()==6&&cp100fx_dsp_preset_applied()==4);
            assert(cp100fx_fx_status(g)==CP100FX_FX_ACTIVE&&cp100fx_fx_status(s)==CP100FX_FX_ACTIVE);
            cp100fx_dsp_chain_service();assert(!cp100fx_dsp_preset_busy());
            block();assert(cp100fx_fx_status(g)==CP100FX_FX_ACTIVE&&cp100fx_fx_status(s)==CP100FX_FX_ACTIVE);
        }
    }
#endif
    cp100fx_dsp_chain_init();
    puts("Preset block transaction PASS");
}
int main(void)
{
    cp100fx_audio_init();preset_test();cp100fx_dsp_chain_init();
    constant(1048576,-524288);block();dry();
#if CP100FX_FX_GATE
    gate();
#else
    assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_GATE,0,1));
#endif
#if CP100FX_FX_SLOTS
    slots();
#endif
#if CP100FX_FX_HOST_EXTENDED
    compact_reverb();delay_heads();tails();spatial();extended();resource_preset();
#endif
    assert(cp100fx_dsp_output_invalid==0);
    printf("FX profile gate=%d slots=%d extended=%d PASS\n",CP100FX_FX_GATE,CP100FX_FX_SLOTS,CP100FX_FX_HOST_EXTENDED);
    return 0;
}
