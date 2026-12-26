#include "fx_common.h"
#if CP100FX_FX_SLOTS
#include "kernels/legacy_compressor.h"
#include "kernels/legacy_resonance_filter.h"
#include "kernels/legacy_chorus.h"
#include "kernels/legacy_flanger.h"
#include "kernels/legacy_phaser.h"
#include "kernels/legacy_eq.h"
#include <string.h>

/* Two independent fixed-position slots. Each has one active algorithm;
 * parameter banks are retained per effect, even when it is not selected.
 * One shared compact interpolated LFO table, prepared before DMA. */
#define BANKS 6u
#define PARAMS 32u
#define WORDS (1u+BANKS*PARAMS)
typedef struct {
    legacy_first_order_coeff hp;
    float step,width,feedback,dry,wet,center;
    unsigned delay,stages;
    int sine;
} mod_control;
typedef struct {
    unsigned kind;
    union {
        legacy_compressor_controls cm;
        legacy_rf_controls rf;
        legacy_chorus_controls ch;
        mod_control mod;
        legacy_eq_controls eq;
    } c;
} slot_control;
typedef union {
    legacy_compressor_state cm;
    legacy_rf_state rf[2];
    legacy_chorus_state ch;
    legacy_flanger_state fl[2];
    legacy_phaser_state ph[2];
    legacy_eq_state eq[2];
} slot_state;
typedef struct {
    fx_mailbox mb;
    volatile unsigned raw[WORDS];
    unsigned applied[WORDS];
    volatile slot_control staged;
    slot_control live;
    slot_state state[CP100FX_FX_HOST_EXTENDED?2:1];
    volatile unsigned active_state,staged_state;
#if CP100FX_FX_HOST_EXTENDED
    slot_control old;
    unsigned old_state;
    volatile unsigned transition;
#endif
} slot;
static slot pre,post;
static float window[2048];
static int tables_ready;
static unsigned index_of(unsigned k,unsigned p){return 1u+(k-1u)*PARAMS+p;}
static unsigned val(const slot *s,unsigned k,unsigned p){return s->raw[index_of(k,p)];}
static const unsigned defaults[BANKS][PARAMS]={
    {32,32,0,10,32}, /* CM */
    {63,0,0,48,32,64,32,32,16,32,32,64,0,0,0}, /* RF */
    {32,48,48,32,0,0}, /* CH */
    {32,1,48,48,24,32,0}, /* FL */
    {32,48,48,64,32,2,0}, /* PH */
    {15,15,15,15,15,0,127,0,0,0,0,0,0,0,0,0} /* EQ gains + cuts */
};
/* EQ positions 7..11 signed frequency offsets, 12..16 signed Q offsets.
 * RF position 16 is a complete optional time in ms (0 selects Rate). */
static int valid(unsigned k,unsigned p,unsigned v)
{
    if(k==CP100FX_FX_RF&&p==16)return v<=65535u;
    if(v>255)return 0;
    switch(k){
    case CP100FX_FX_CM:return p<5&&v<=127;
    case CP100FX_FX_RF:
        if(p>=13||v>127)return 0;
        if(p==1||p==2)return v<=2;
        if(p==12)return v<=6;
        return 1;
    case CP100FX_FX_CH:return p<6&&v<=127&&(p!=4||v<=5);
    case CP100FX_FX_FL:return p<7&&v<=127&&(p!=1||v<=1);
    case CP100FX_FX_PH:return p<7&&v<=127&&(p!=5||v<=4);
    case CP100FX_FX_EQ:
        if(p<5)return v<=30;
        if(p<7)return v<=127;
        if(p<12){
            int8_t o=(int8_t)(uint8_t)v;
            int hz=legacy_eq_frequency(p-7,o);
            return hz>0&&hz<24000;
        }
        if(p<17)return legacy_eq_q((int8_t)(uint8_t)v)>0.f;
        return 0;
    }
    return 0;
}
static slot_control prepare(const slot *s)
{
    slot_control c;unsigned i,k=s->raw[0];
    memset(&c,0,sizeof c);c.kind=k;
    switch(k){
    case CP100FX_FX_CM:{
        uint8_t w[5];for(i=0;i<5;i++)w[i]=(uint8_t)val(s,k,i);
        (void)legacy_compressor_init(&c.c.cm,w);break;
    }
    case CP100FX_FX_RF:
        for(i=0;i<13;i++)(void)legacy_rf_set(&c.c.rf,i,(uint8_t)val(s,k,i));
        if(val(s,k,16)){unsigned ms=val(s,k,16);(void)legacy_rf_set(&c.c.rf,13,(uint8_t)(ms>>8));(void)legacy_rf_set(&c.c.rf,14,(uint8_t)ms);}
        c.c.rf.enabled=1;break;
    case CP100FX_FX_CH:
        (void)legacy_chorus_set(&c.c.ch,4,(uint8_t)val(s,k,4));
        for(i=0;i<6;i++)if(i!=4)(void)legacy_chorus_set(&c.c.ch,i,(uint8_t)val(s,k,i));
        /* Recompute geometry/rate for every type instead of retaining a
         * previous mode's controls (LEG-004). */
        legacy_chorus_rate(&c.c.ch);c.c.ch.enabled=1;break;
    case CP100FX_FX_FL:{
        mod_control *m=&c.c.mod;legacy_crossfade_t g=legacy_mod_mix((uint8_t)val(s,k,0));
        m->dry=g.dry;m->wet=g.wet;m->sine=(int)val(s,k,1);
        m->step=legacy_flanger_step((uint8_t)val(s,k,2));
        m->width=legacy_flanger_width((uint8_t)val(s,k,3));
        m->delay=(unsigned)(8.062992095947266f*val(s,k,4));
        m->feedback=legacy_flanger_feedback((uint8_t)val(s,k,5));
        m->hp=legacy_first_order(legacy_mod_hpf_argument((uint8_t)val(s,k,6)),1);break;
    }
    case CP100FX_FX_PH:{
        mod_control *m=&c.c.mod;legacy_crossfade_t g=legacy_mod_mix((uint8_t)val(s,k,0));
        m->dry=g.dry;m->wet=g.wet;m->step=legacy_phaser_step((uint8_t)val(s,k,1));
        m->center=legacy_phaser_center((uint8_t)val(s,k,2));
        m->width=legacy_phaser_width((uint8_t)val(s,k,3));
        m->feedback=legacy_phaser_feedback((uint8_t)val(s,k,4));
        m->stages=legacy_phaser_stages((uint8_t)val(s,k,5));
        m->hp=legacy_first_order(legacy_mod_hpf_argument((uint8_t)val(s,k,6)),1);break;
    }
    case CP100FX_FX_EQ:
        legacy_eq_init(&c.c.eq);
        for(i=0;i<7;i++)(void)legacy_eq_set(&c.c.eq,i,(uint8_t)val(s,k,i));
        for(i=0;i<5;i++)(void)legacy_eq_set_band(&c.c.eq,i,(uint8_t)val(s,k,7+i));
        for(i=0;i<5;i++)(void)legacy_eq_set_band(&c.c.eq,5+i,(uint8_t)val(s,k,12+i));
        c.c.eq.enabled=1;break;
    }
    return c;
}
static int slot_init(slot *s)
{
    unsigned k,i;
    fx_mailbox_init(&s->mb);s->raw[0]=s->applied[0]=CP100FX_FX_CM;
    for(k=1;k<=BANKS;k++)for(i=0;i<PARAMS;i++)
        s->raw[index_of(k,i)]=s->applied[index_of(k,i)]=defaults[k-1][i];
    if(!tables_ready){
        legacy_lfo_prepare();
        legacy_chorus_make_window(window);tables_ready=1;
    }
    s->active_state=s->staged_state=0;
#if CP100FX_FX_HOST_EXTENDED
    s->transition=0;
#endif
    s->live=prepare(s);s->staged=s->live;return 1;
}
static void slot_reset_state(slot_state *state,unsigned kind)
{
    memset(state,0,sizeof *state);
    if(kind==CP100FX_FX_CM)legacy_compressor_reset(&state->cm);
    if(kind==CP100FX_FX_RF)state->rf[0].seed=state->rf[1].seed=1u;
    if(kind==CP100FX_FX_CH){state->ch.ramp=1.f;state->ch.held_mod=.5f;}
    if(kind==CP100FX_FX_FL)state->fl[0].ramp=state->fl[1].ramp=1.f;
    if(kind==CP100FX_FX_PH)state->ph[0].ramp=state->ph[1].ramp=1.f;
}
static int slot_validate(slot *s,unsigned p,unsigned v)
{
    unsigned k,i;
    if(s->mb.status==CP100FX_FX_FAULT)return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE)return v<=1;
    if(p==CP100FX_FX_PARAM_TYPE){
#if CP100FX_FX_HOST_EXTENDED
        return v>=1&&v<=BANKS&&!s->transition&&s->mb.published==s->mb.consumed;
#else
        return v>=1&&v<=BANKS&&fx_is_stopped(&s->mb);
#endif
    }
    if(p<16||p>=16+BANKS*PARAMS)return 0;
    k=(p-16)/PARAMS+1;i=(p-16)%PARAMS;
    return valid(k,i,v);
}
static int slot_set(slot *s,unsigned p,unsigned v)
{
    if(!slot_validate(s,p,v))return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE)return fx_request_enable(&s->mb,v);
    if(p==CP100FX_FX_PARAM_TYPE)s->raw[0]=v;
    else s->raw[1u+p-16u]=v;
    return 1;
}
static slot *slot_for(unsigned id)
{return id==CP100FX_DSP_MODULE_FX_PRE?&pre:&post;}
static int slot_check(unsigned id,unsigned p,unsigned v)
{return slot_validate(slot_for(id),p,v);}
static void slot_rollback(unsigned id)
{
    slot *s=slot_for(id);
    /* Only type preparation can reset a state, and only while OFF. */
    #if !CP100FX_FX_HOST_EXTENDED
    if(s->staged.kind!=s->live.kind)slot_reset_state(&s->state[s->active_state],s->live.kind);
#endif
    s->staged_state=s->active_state;s->staged=s->live;
}
int cp100fx_fx_slots_view(unsigned id,fx_control_view *v)
{
    slot *s;
    if(id!=CP100FX_DSP_MODULE_FX_PRE&&id!=CP100FX_DSP_MODULE_FX_POST)return 0;
    s=slot_for(id);*v=(fx_control_view){&s->mb,s->raw,s->applied,WORDS,slot_check,slot_rollback,1};
    return 1;
}
static void slot_service(slot *s)
{
    unsigned i,changed=s->mb.requested!=s->mb.staged_enable;
    if(!fx_can_publish(&s->mb))return;
    for(i=0;i<WORDS;i++)if(s->raw[i]!=s->applied[i])changed=1;
    if(!changed)return;
    s->staged_state=s->active_state;
    if(s->raw[0]!=s->applied[0]){
#if CP100FX_FX_HOST_EXTENDED
        if(s->transition)return;
        s->staged_state^=1u;
#else
        if(s->mb.status!=CP100FX_FX_OFF||s->mb.staged_enable)return;
#endif
        slot_reset_state(&s->state[s->staged_state],s->raw[0]);
    }
    s->staged=prepare(s);
    for(i=0;i<WORDS;i++)s->applied[i]=s->raw[i];
    fx_publish(&s->mb);
}
static fx_pair slot_tick_one(slot_state *state,slot_control *c,fx_pair x)
{
    float a=x.l,b=x.r;
    switch(c->kind){
    case CP100FX_FX_CM:{
        float peak=fmaxf(fabsf(a),fabsf(b));
        float y=legacy_compressor_process(&state->cm,&c->c.cm,peak,1);
        float g=peak>1.e-20f?y/peak:0.f;
        a*=g;b*=g;break;
    }
    case CP100FX_FX_RF:
        (void)legacy_rf_process_original(&state->rf[0],&c->c.rf,a,&a);
        (void)legacy_rf_process_original(&state->rf[1],&c->c.rf,b,&b);break;
    case CP100FX_FX_CH:{
        float mono=.5f*a+.5f*b;
        if(c->c.ch.type==6u)state->ch.held_mod=.5f;
        legacy_chorus_pair y=legacy_chorus_tick(&state->ch,&c->c.ch,
            (legacy_chorus_pair){mono,mono},0,0,0,window);
        /* Original mono-to-stereo wet network, but don't collapse existing
         * stereo dry input in the post slot. */
        a=y.a+c->c.ch.dry*(a-mono);b=y.b+c->c.ch.dry*(b-mono);break;
    }
    case CP100FX_FX_FL:{
        mod_control *m=&c->c.mod;
        a=legacy_flanger_tick(&state->fl[0],a,m->hp,m->step,m->width,m->delay,m->feedback,m->dry,m->wet,m->sine,0,1);
        b=legacy_flanger_tick(&state->fl[1],b,m->hp,m->step,m->width,m->delay,m->feedback,m->dry,m->wet,m->sine,0,1);break;
    }
    case CP100FX_FX_PH:{
        mod_control *m=&c->c.mod;
        a=legacy_phaser_tick(&state->ph[0],a,m->hp,m->step,m->width,m->center,m->stages,m->feedback,m->dry,m->wet,1);
        b=legacy_phaser_tick(&state->ph[1],b,m->hp,m->step,m->width,m->center,m->stages,m->feedback,m->dry,m->wet,1);break;
    }
    case CP100FX_FX_EQ:
        a=legacy_eq_post(&state->eq[0],&c->c.eq,a);
        b=legacy_eq_post(&state->eq[1],&c->c.eq,b);break;
    }
    return (fx_pair){a,b};
}
static fx_pair slot_tick(void *context,fx_pair x)
{
    slot *s=context;
    fx_pair y=slot_tick_one(&s->state[s->active_state],&s->live,x);
#if CP100FX_FX_HOST_EXTENDED
    if(s->transition){
        fx_pair old=slot_tick_one(&s->state[s->old_state],&s->old,x);
        float g=(float)(129u-s->transition)*(1.f/128.f);
        y.l=old.l+(y.l-old.l)*g;y.r=old.r+(y.r-old.r)*g;
        --s->transition;
    }
#endif
    return y;
}
static int slot_process(slot *s,cp100fx_dsp_block_t *b)
{
    int result;
    if(fx_pending(&s->mb)){
#if CP100FX_FX_HOST_EXTENDED
        if(s->staged.kind!=s->live.kind){
            s->old=s->live;s->old_state=s->active_state;
            s->transition=s->mb.fade?128u:0u;
        }
#endif
        s->active_state=s->staged_state;s->live=s->staged;fx_ack(&s->mb);
    }
    result=fx_render(&s->mb,b,slot_tick,s);
#if CP100FX_FX_HOST_EXTENDED
    if(s->mb.status==CP100FX_FX_OFF||s->mb.status==CP100FX_FX_FAULT)s->transition=0;
#endif
    return result;
}
#define SLOT_API(prefix,obj,id) \
static int prefix##_init(void){return slot_init(&obj);} \
static int prefix##_reset(void){slot_reset_state(&obj.state[obj.active_state],obj.live.kind);return 1;} \
static int prefix##_needs(void){return fx_needs(&obj.mb);} \
static int prefix##_process(cp100fx_dsp_block_t *b){return slot_process(&obj,b);} \
static int prefix##_set(unsigned p,unsigned v){return slot_set(&obj,p,v);} \
const cp100fx_dsp_module_t cp100fx_dsp_fx_##prefix={id,prefix##_init,prefix##_reset,prefix##_needs,prefix##_process,prefix##_set}
SLOT_API(pre,pre,CP100FX_DSP_MODULE_FX_PRE);
SLOT_API(post,post,CP100FX_DSP_MODULE_FX_POST);
void cp100fx_fx_slots_service(void){slot_service(&pre);slot_service(&post);}
unsigned cp100fx_fx_slots_status(unsigned id)
{return id==CP100FX_DSP_MODULE_FX_PRE?pre.mb.status:post.mb.status;}
#else
typedef int cp100fx_fx_slots_disabled;
#endif
