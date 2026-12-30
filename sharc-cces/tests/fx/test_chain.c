#include "../../source/dsp/dsp_chain.h"
#include "../../source/audio/audio.h"
#include "../../source/modules/fx_slot.h"
#include "../../source/modules/chorus/chorus.h"
#include "../../source/modules/flanger/flanger.h"
#include "../../source/modules/eq/eq.h"
#include "../../source/modules/master_eq/master_eq.h"
#include "../../source/modules/phaser/phaser.h"
#include "../../source/modules/tremolo/tremolo.h"
#include "../../source/modules/resonance_filter/resonance_filter.h"
#include "../../source/memory/fx_pool.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Stub fixed modules for routing verification. No target NAM/IR claim. */
static int ok(void *p){(void)p;return 1;}
static int idle(const void *p){(void)p;return 0;}
static int reject(void *ctx,unsigned p,unsigned v){(void)ctx;(void)p;(void)v;return 0;}
static int unchanged(void *p,cp100fx_dsp_block_t *b){(void)p;(void)b;return 0;}
static unsigned int fixed_on;
static int fixed_needs(const void *p){(void)p;return fixed_on!=0u;}
static int nam_process(void *p,cp100fx_dsp_block_t *b)
{
    (void)p; assert(!b->right);
    for(unsigned i=0;i<b->frames;++i) b->left[i]+=.125f;
    return 1;
}
static int ir_process(void *p,cp100fx_dsp_block_t *b)
{
    (void)p; assert(b->right);
    for(unsigned i=0;i<b->frames;++i) b->right[i] = b->left[i] *= 2.f;
    return 1;
}
const cp100fx_dsp_ops_t cp100fx_nam={CP100FX_DSP_MODULE_NAM,CP100FX_DSP_MONO,1u,ok,ok,fixed_needs,nam_process,reject,0};
const cp100fx_dsp_ops_t cp100fx_gate={CP100FX_DSP_MODULE_GATE,CP100FX_DSP_MONO,1u,ok,ok,idle,unchanged,reject,0};
const cp100fx_dsp_ops_t cp100fx_ir={CP100FX_DSP_MODULE_IR,CP100FX_DSP_MONO_STEREO,1u,ok,ok,fixed_needs,ir_process,reject,0};

typedef struct {unsigned int on, gain, calls;} state_t;
static int init(void *p)
{
    state_t *s=p;
    s->on=s->calls=0u;
    s->gain=1u;
    return 1;
}
static int reset(void *p){(void)p;return 1;}
static int needs(const void *p){return ((const state_t *)p)->on!=0u;}
static int set(void *p,unsigned id,unsigned v)
{
    state_t *s=p;
    if(id==CP100FX_DSP_PARAM_ENABLE && v<=1u){s->on=v;return 1;}
    if(id==CP100FX_DSP_PARAM_FX_BASE && v<=4u){s->gain=v;return 1;}
    return 0;
}
static int mono(void *p,cp100fx_dsp_block_t *b)
{
    state_t *s=p;
    assert(b->right==0);
    ++s->calls;
    for(unsigned i=0;i<b->frames;++i)b->left[i]*=(float)s->gain;
    return 1;
}
static int stereo(void *p,cp100fx_dsp_block_t *b)
{
    state_t *s=p;
    assert(b->right!=0);
    ++s->calls;
    for(unsigned i=0;i<b->frames;++i){
        b->left[i]*=(float)s->gain;
        b->right[i]*=(float)s->gain;
    }
    return 1;
}
/* Same type ID, separate mono/stereo operations and independent contexts. */
static const cp100fx_dsp_ops_t mono_ops={99u,1u,sizeof(state_t),init,reset,needs,mono,set,0};
static const cp100fx_dsp_ops_t stereo_ops={99u,2u,sizeof(state_t),init,reset,needs,stereo,set,0};
static int fail_init(void *p){(void)p;return 0;}
static const cp100fx_dsp_ops_t bad_ops={100u,2u,sizeof(state_t),fail_init,reset,needs,stereo,set,0};
static const cp100fx_dsp_ops_t classic_preamp={CP100FX_FX_TYPE_PREAMP,1u,sizeof(state_t),init,reset,needs,mono,set,0};
static const cp100fx_dsp_ops_t external_er={CP100FX_FX_TYPE_EARLY_REFLECTIONS,2u,sizeof(state_t),init,reset,needs,stereo,set,0};
static const cp100fx_dsp_ops_t classic_amp={CP100FX_FX_TYPE_POWER_AMP,2u,sizeof(state_t),init,reset,needs,stereo,set,0};
static const cp100fx_dsp_ops_t huge_ops={101u,2u,9000u*sizeof(float),init,reset,needs,stereo,set,0};

static void finish(unsigned id)
{
    cp100fx_dsp_service();
    assert(cp100fx_dsp_assignment_status(id)==CP100FX_ASSIGN_OK);
}

static cp100fx_fx_pool_stats_t stats(void)
{
    cp100fx_fx_pool_stats_t result;
    cp100fx_fx_pool_stats(&result);
    return result;
}

int main(void)
{
    int l[32],r[32],a[32],b[32];
    cp100fx_audio_init();
    cp100fx_dsp_chain_init();
    for(unsigned i=0;i<32u;++i){l[i]=524288;r[i]=-524288;}

    /* Empty slots retain integer gain with mono L duplicated. */
    assert(!cp100fx_dsp_context(CP100FX_DSP_MODULE_EQ1));
    assert(!cp100fx_dsp_context(CP100FX_DSP_MODULE_EQ2));
    assert(!cp100fx_dsp_context(CP100FX_DSP_MODULE_RV));
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_RV,&cp100fx_chorus_stereo)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX1,&classic_preamp)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&classic_amp)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&external_er)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_EQ1,&cp100fx_chorus_mono)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_EQ2,&cp100fx_eq_mono)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&cp100fx_resonance_filter_stereo)==CP100FX_ASSIGN_INVALID);
    assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX1,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(!cp100fx_dsp_context(CP100FX_DSP_MODULE_FX1));
    assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM));
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_NAM,0)==CP100FX_ASSIGN_INVALID);
    assert(!stats().used);
    cp100fx_dsp_chain_process(l,r,a,b,32u);
    assert(!memcmp(l,a,sizeof l)&&!memcmp(l,b,sizeof l));

    /* Each slot gets an independently allocated instance of the same type.
     * Reject channel mismatch before touching memory. */
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX1,&stereo_ops)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX1,&mono_ops)==CP100FX_ASSIGN_PENDING);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&stereo_ops)==CP100FX_ASSIGN_BUSY);
    finish(CP100FX_DSP_MODULE_FX1);
    state_t *pre=cp100fx_dsp_context(CP100FX_DSP_MODULE_FX1);
    assert(pre && !pre->on);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&stereo_ops)==CP100FX_ASSIGN_PENDING);
    finish(CP100FX_DSP_MODULE_FX2);
    state_t *post=cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2);
    assert(post && post!=pre && stats().allocations==2u);
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX1,CP100FX_DSP_PARAM_FX_BASE,2u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX2,CP100FX_DSP_PARAM_FX_BASE,1u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX1,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX2,CP100FX_DSP_PARAM_ENABLE,1u));
    fixed_on=1u;
    cp100fx_dsp_chain_process(l,r,a,b,32u);
    /* FX1 (x2), NAM (+1/8), IR (x2), FX2 (x1). */
    for(unsigned i=0;i<32u;++i){assert(a[i]==4194304);assert(b[i]==4194304);}
    assert(pre->calls==1u && post->calls==1u);

    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX1,CP100FX_DSP_PARAM_ENABLE,0u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX2,CP100FX_DSP_PARAM_FX_BASE,2u));
    fixed_on=0u;
    cp100fx_dsp_chain_process(l,r,a,b,32u);
    for(unsigned i=0;i<32u;++i){assert(a[i]==2*l[i]);assert(b[i]==2*l[i]);}
    assert(pre->calls==1u && post->calls==2u);

    /* Failed preflight leaves the running effect and its controls intact. */
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&huge_ops)==CP100FX_ASSIGN_NO_MEMORY);
    assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2)==post && post->on && post->gain==2u);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&stereo_ops)==CP100FX_ASSIGN_OK);
    assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2)==post);

    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX1,&cp100fx_chorus_stereo)==CP100FX_ASSIGN_INVALID);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&cp100fx_chorus_stereo)==CP100FX_ASSIGN_PENDING);
    assert(!cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2));
    assert(!cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX2,CP100FX_DSP_PARAM_ENABLE,1u));
    cp100fx_dsp_service();
    assert(cp100fx_dsp_assignment_status(CP100FX_DSP_MODULE_FX2)==CP100FX_ASSIGN_PENDING);
    assert(stats().allocations==2u); /* old state cannot be freed before ISR ack */
    cp100fx_dsp_chain_process(l,r,a,b,32u);
    finish(CP100FX_DSP_MODULE_FX2);
    cp100fx_chorus_instance_t *chorus=cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2);
    assert(chorus && !chorus->enabled && stats().allocations==2u);
    assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_FX1)==pre);
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX1,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX2,CP100FX_DSP_PARAM_ENABLE,1u));
    for(unsigned i=0;i<4u;++i)cp100fx_dsp_chain_process(l,r,a,b,32u);
    assert(chorus->sw.mix==1.f);

    /* Live real Chorus -> real Flanger. No overlap, free only after fade.
     * The other slot continues processing and is never moved. */
    size_t old_used=stats().used;
    unsigned calls=pre->calls;
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&cp100fx_flanger_stereo)==CP100FX_ASSIGN_PENDING);
    for(unsigned i=0;i<4u;++i){
        cp100fx_dsp_service();
        cp100fx_dsp_chain_process(l,r,a,b,32u);
        assert(cp100fx_dsp_assignment_status(CP100FX_DSP_MODULE_FX2)==CP100FX_ASSIGN_PENDING);
        assert(stats().used==old_used);
    }
    cp100fx_dsp_service();
    assert(stats().used==old_used && chorus->sw.mix==0.f);
    cp100fx_dsp_chain_process(l,r,a,b,32u); /* acknowledges fully idle */
    finish(CP100FX_DSP_MODULE_FX2);
    assert(stats().used>old_used && stats().allocations==2u);
    cp100fx_flanger_instance_t *flanger=cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2);
    assert(flanger && !flanger->enabled && pre->calls==calls+5u);
    assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_FX1)==pre);

    /* Preparation failure after retirement leaves the slot empty,
     * returns its extent and cannot expose partially initialized state. */
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&bad_ops)==CP100FX_ASSIGN_PENDING);
    cp100fx_dsp_chain_process(l,r,a,b,32u);
    cp100fx_dsp_service();
    assert(cp100fx_dsp_assignment_status(CP100FX_DSP_MODULE_FX2)==CP100FX_ASSIGN_INIT_FAILED);
    assert(!cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2) && stats().allocations==1u);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX1,0)==CP100FX_ASSIGN_PENDING);
    cp100fx_dsp_chain_process(l,r,a,b,32u);
    finish(CP100FX_DSP_MODULE_FX1);
    assert(!stats().used && !stats().allocations);
    cp100fx_dsp_chain_process(l,r,a,b,32u);
    assert(!memcmp(l,a,sizeof l)&&!memcmp(l,b,sizeof l));

    /* Real two Chorus contexts with independent controls and histories. */
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX1,&cp100fx_chorus_mono)==CP100FX_ASSIGN_PENDING);
    finish(CP100FX_DSP_MODULE_FX1);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX2,&cp100fx_chorus_stereo)==CP100FX_ASSIGN_PENDING);
    finish(CP100FX_DSP_MODULE_FX2);
    cp100fx_chorus_mono_instance_t *mc=cp100fx_dsp_context(CP100FX_DSP_MODULE_FX1);
    cp100fx_chorus_instance_t *sc=cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2);
    assert(mc && sc && (void*)mc!=(void*)sc);
    assert(stats().allocations==2u);
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX1,CP100FX_DSP_PARAM_FX_BASE+4u,1u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX2,CP100FX_DSP_PARAM_FX_BASE+4u,4u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX1,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_FX2,CP100FX_DSP_PARAM_ENABLE,1u));
    for(unsigned i=0u;i<160u;++i)cp100fx_dsp_chain_process(l,r,a,b,32u);
    assert(mc->c.type==2u && sc->c.type==5u);
    assert(mc->sw.mix==1.f && sc->sw.mix==1.f);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_FX1,&cp100fx_flanger_mono)==CP100FX_ASSIGN_PENDING);
    for(unsigned i=0u;i<5u;++i)cp100fx_dsp_chain_process(l,r,a,b,32u);
    finish(CP100FX_DSP_MODULE_FX1);
    assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2)==sc);
    assert(sc->c.type==5u && sc->sw.mix==1.f);
    assert(stats().allocations==2u);
    /* All supported real shape pairs with both dedicated EQs resident.
     * This is host admission, not target placement or CPU admission. */
    const cp100fx_dsp_ops_t *const monos[] = {&cp100fx_eq_mono, &cp100fx_master_eq_mono, &cp100fx_chorus_mono, &cp100fx_flanger_mono, &cp100fx_phaser_mono, &cp100fx_tremolo_mono, &cp100fx_resonance_filter_mono};
    const cp100fx_dsp_ops_t *const stereos[] = {&cp100fx_eq_stereo, &cp100fx_master_eq_stereo, &cp100fx_chorus_stereo, &cp100fx_flanger_stereo, &cp100fx_phaser_stereo, &cp100fx_tremolo_stereo};
    const unsigned slots[] = {CP100FX_DSP_MODULE_FX1, CP100FX_DSP_MODULE_FX2};
    for(unsigned s=0u;s<2u;++s){
        assert(cp100fx_dsp_assign(slots[s],0)==CP100FX_ASSIGN_PENDING);
        for(unsigned k=0u;k<5u;++k)cp100fx_dsp_chain_process(l,r,a,b,32u);
        finish(slots[s]);
    }
    assert(!stats().used && !stats().allocations);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_EQ1,&cp100fx_eq_mono)==CP100FX_ASSIGN_PENDING);
    finish(CP100FX_DSP_MODULE_EQ1);
    assert(cp100fx_dsp_assign(CP100FX_DSP_MODULE_EQ2,&cp100fx_eq_stereo)==CP100FX_ASSIGN_PENDING);
    finish(CP100FX_DSP_MODULE_EQ2);
    cp100fx_eq_mono_instance_t *eq1=cp100fx_dsp_context(CP100FX_DSP_MODULE_EQ1);
    cp100fx_eq_instance_t *eq2=cp100fx_dsp_context(CP100FX_DSP_MODULE_EQ2);
    assert(eq1 && eq2 && (void*)eq1!=(void*)eq2 && stats().allocations==2u);
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_EQ1,CP100FX_DSP_PARAM_FX_BASE,14u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_EQ2,CP100FX_DSP_PARAM_FX_BASE,16u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_EQ1,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(cp100fx_dsp_set_parameter(CP100FX_DSP_MODULE_EQ2,CP100FX_DSP_PARAM_ENABLE,1u));
    const size_t eq_used=stats().used;
    for(unsigned m=0u;m<7u;++m)for(unsigned z=0u;z<6u;++z){
        assert(cp100fx_dsp_assign(slots[0],monos[m])==CP100FX_ASSIGN_PENDING);
        finish(slots[0]);
        assert(cp100fx_dsp_assign(slots[1],stereos[z])==CP100FX_ASSIGN_PENDING);
        finish(slots[1]);
        assert(stats().allocations==4u);
        assert(cp100fx_dsp_context(slots[0])!=cp100fx_dsp_context(slots[1]));
        assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_EQ1)==eq1);
        assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_EQ2)==eq2);
        for(unsigned s=0u;s<2u;++s)
            assert(cp100fx_dsp_set_parameter(slots[s],CP100FX_DSP_PARAM_ENABLE,1u));
        for(unsigned k=0u;k<8u;++k)cp100fx_dsp_chain_process(l,r,a,b,32u);
        for(unsigned s=0u;s<2u;++s){
            assert(cp100fx_dsp_assign(slots[s],0)==CP100FX_ASSIGN_PENDING);
            for(unsigned k=0u;k<5u;++k)cp100fx_dsp_chain_process(l,r,a,b,32u);
            finish(slots[s]);
        }
        assert(stats().used==eq_used && stats().allocations==2u);
    }
    assert(eq1->applied==eq1->generation && eq2->applied==eq2->generation);
    const unsigned eq_slots[]={CP100FX_DSP_MODULE_EQ1,CP100FX_DSP_MODULE_EQ2};
    for(unsigned s=0u;s<2u;++s){
        assert(cp100fx_dsp_assign(eq_slots[s],0)==CP100FX_ASSIGN_PENDING);
        for(unsigned k=0u;k<5u;++k)cp100fx_dsp_chain_process(l,r,a,b,32u);
        finish(eq_slots[s]);
    }
    assert(!stats().used && !stats().allocations);
    puts("42 real mono/stereo pairs with two dedicated EQ instances: pool admission and retirement PASS");
    puts("Shared FX pool, real dual Chorus, mono/stereo routing and replacement PASS");
    return 0;
}
