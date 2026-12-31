#include "fx_reverb_legacy_spring.h"
#include <string.h>
#define NONE 2u
static int prepare(fx_reverb_legacy_spring_controls *c,const unsigned *raw)
{
    unsigned sz=legacy_rvd_size_word(raw[3]);
    memset(c,0,sizeof *c);
    c->type=raw[1];c->delay=legacy_rv_predelay_ticks((fx_u8)raw[9]);
    c->size_gain=.5f+.01875f*(sz-24u);
    c->dry=legacy_rv_dry(raw[0]);c->wet=legacy_reverb_wet((fx_u8)raw[0]);
    legacy_rv_spring_time(&c->cc,raw[2]);
    c->hp=legacy_first_order(legacy_time_hpf_argument((fx_u8)raw[6]),1);
    c->lp=legacy_first_order(legacy_time_lpf_argument((fx_u8)raw[5]),0);
    return 1;
}
static void init_voice(fx_reverb_legacy_spring_voice *v,const fx_reverb_legacy_spring_controls *c,unsigned enabled,unsigned tails,float dry)
{
    float *ring=v->core.ring;float *pre=v->pre.ring;
    memset(v,0,sizeof *v);v->core.ring=ring;v->pre.ring=pre;
    memset(ring,0,LEGACY_RV_SPRING_RING*sizeof(float));memset(pre,0,LEGACY_RV_PRE_WORDS*sizeof(float));v->live=v->target=*c;
    v->ret.hp=c->hp;v->ret.lp=c->lp;
    fx_tail_init(&v->tail);v->tail.enabled=enabled;v->tail.tails=tails;v->tail.dry=dry;
}
void fx_reverb_legacy_spring_reset(fx_reverb_legacy_spring *s)
{
    fx_reverb_legacy_spring_controls c;
    s->active=0;s->retiring=NONE;
    if(prepare(&c,s->raw))init_voice(&s->voice[0],&c,s->enabled,s->tails,1.f);
}
int fx_reverb_legacy_spring_init(fx_reverb_legacy_spring *s,float *primary,float *spare,unsigned words_per_voice)
{
    const unsigned defaults[10]={32,4,60,55,64,0,0,32,64,0};
    if(!s||!primary||primary==spare||words_per_voice<fx_reverb_legacy_spring_voice_words)return 0;
    memset(s,0,sizeof *s);
    s->voice[0].core.ring=primary;s->voice[1].core.ring=spare;
    s->voice[0].pre.ring=primary+LEGACY_RV_SPRING_RING;
    s->voice[1].pre.ring=spare?spare+LEGACY_RV_SPRING_RING:0;
    memcpy(s->raw,defaults,sizeof defaults);s->tails=1;
    fx_reverb_legacy_spring_reset(s);return 1;
}
int fx_reverb_legacy_spring_active(const fx_reverb_legacy_spring *s)
{return fx_tail_active(&s->voice[s->active].tail)||s->retiring!=NONE;}
int fx_reverb_legacy_spring_set(fx_reverb_legacy_spring *s,unsigned p,unsigned value)
{
    fx_reverb_legacy_spring_voice *v=&s->voice[s->active];
    if(p==FX_ENABLE){
        if(value>1)return 0;
        if(value&&!fx_tail_active(&v->tail)){
            fx_reverb_legacy_spring_controls c;
            if(!prepare(&c,s->raw))return 0;
            init_voice(v,&c,0,s->tails,1.f);
        }
        s->enabled=value;return fx_tail_set(&v->tail,p,value);
    }
    if(p==FX_TAILS){
        if(value>1)return 0;
        s->tails=value;(void)fx_tail_set(&v->tail,p,value);
        if(s->retiring!=NONE)(void)fx_tail_set(&s->voice[s->retiring].tail,p,value);
        return 1;
    }
    if(p>=10||value>127||(p==1&&(value!=4)))return 0;
    if(s->raw[p]==value)return 1;
    {
        unsigned next[10];fx_reverb_legacy_spring_controls c;
        memcpy(next,s->raw,sizeof next);next[p]=value;
        if(!prepare(&c,next))return 0;
        if(p==1||p==9){
            float dry=v->tail.dry;
            if(fx_tail_active(&v->tail)){
                if(s->retiring!=NONE||!s->voice[s->active^1u].core.ring)return 0;
                (void)fx_tail_set(&v->tail,FX_ENABLE,0);
                s->retiring=s->active;s->active^=1u;v=&s->voice[s->active];
            }
            init_voice(v,&c,s->enabled,s->tails,dry);
        }else {
            v->target=c;
            if(p==3&&!fx_tail_active(&v->tail))v->live.size_gain=c.size_gain;
        }
        memcpy(s->raw,next,sizeof next);return 1;
    }
}
static void coeff(legacy_first_order_coeff *a,legacy_first_order_coeff b)
{a->b0=fx_approach(a->b0,b.b0);a->b1=fx_approach(a->b1,b.b1);a->a1=fx_approach(a->a1,b.a1);}
#define SMOOTH(a,b) ((a)=fx_approach((a),(b)))
static legacy_rv_pair tick(fx_reverb_legacy_spring_voice *v,float mono)
{
    fx_reverb_legacy_spring_controls *a=&v->live,*t=&v->target;
    legacy_rv_pair y;
    fx_tail_tick(&v->tail,t->dry);mono*=v->tail.send;
    if(!v->parity){
        float x;
        SMOOTH(a->wet,t->wet);SMOOTH(a->size_gain,t->size_gain);
        for(unsigned i=0;i<7;i++)SMOOTH(a->cc.spring[i],t->cc.spring[i]);
        x=legacy_rv_pre_tick(&v->pre,mono,a->delay,a->size_gain,1.f);
        v->held=legacy_rv_spring(&v->core,&a->cc,x);
        v->core.cursor=(v->core.cursor-1u)&(LEGACY_RV_SPRING_RING-1u);
    }
    v->parity^=1u;
    coeff(&v->ret.hp,t->hp);coeff(&v->ret.lp,t->lp);
    y=reverb_return_tick(&v->ret,(legacy_rv_pair){v->held.a*a->wet,v->held.b*a->wet});
    fx_tail_observe(&v->tail,mono,y.a,y.b,9u*FX_SAMPLE_RATE);
    return (legacy_rv_pair){y.a*v->tail.wet,y.b*v->tail.wet};
}
#undef SMOOTH
int fx_reverb_legacy_spring_process(fx_reverb_legacy_spring *s,fx_block b)
{
    fx_reverb_legacy_spring_voice *v=&s->voice[s->active];
    if(!fx_valid_block(b))return -1;
    if(!fx_reverb_legacy_spring_active(s))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i];
        legacy_rv_pair y={0,0};
        if(fx_tail_active(&v->tail))y=tick(v,.5f*l+.5f*r);
        if(s->retiring!=NONE){
            fx_reverb_legacy_spring_voice *old=&s->voice[s->retiring];
            legacy_rv_pair z=tick(old,0);
            y.a+=z.a;y.b+=z.b;if(!fx_tail_active(&old->tail))s->retiring=NONE;
        }
        b.left[i]=l*v->tail.dry+y.a;b.right[i]=r*v->tail.dry+y.b;
    }
    return 1;
}

int fx_reverb_legacy_spring_service_size(fx_reverb_legacy_spring *s)
{(void)s;return 0;} /* Size is input gain, not geometry. */
