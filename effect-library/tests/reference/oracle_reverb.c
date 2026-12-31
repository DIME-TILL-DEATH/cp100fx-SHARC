#include "oracle_reverb.h"
#include <string.h>
#define NONE 2u
static int prepare(oracle_reverb_controls *c,const unsigned *raw)
{
    unsigned sz=oracle_legacy_rvd_size_word(raw[3]);
    float n=oracle_legacy_rv_n(raw[3]),scale=raw[3]==127?6.f:.3f+5.7f*n*n;
    memset(c,0,sizeof *c);
    c->type=raw[1];c->delay=oracle_legacy_rv_predelay_ticks((uint8_t)raw[9]);
    c->size_gain=.5f+.01875f*(sz-24u);
    c->dry=legacy_rv_dry(raw[0]);c->wet=oracle_legacy_reverb_wet((uint8_t)raw[0]);
    oracle_legacy_rvd_lengths(&c->dc,oracle_legacy_rvd_scale(sz));oracle_legacy_rvd_gains(&c->dc,raw[2]);
    c->dc.damping=oracle_legacy_rvd_damping(raw[4]);
    c->step=1.e-7f+3.937007875265408e-7f*raw[7];c->dc.phase_step=c->step;
    c->cc.time=oracle_legacy_reverb_time_control((uint8_t)raw[2]);
    c->cc.damp1=oracle_legacy_rv_n(127u-raw[4]);c->cc.damp2=oracle_legacy_rv_n(raw[4]);
    c->cc.diffusion=oracle_legacy_reverb_diffusion((uint8_t)raw[8]);
    c->cc.width=c->type>=5?0:255.f*scale;
    oracle_legacy_rv_spring_time(&c->cc,raw[2]);
    c->hp=legacy_first_order(legacy_time_hpf_argument((uint8_t)raw[6]),1);
    c->lp=legacy_first_order(legacy_time_lpf_argument((uint8_t)raw[5]),0);
    return oracle_legacy_rvd_valid(&c->dc)&&(!c->type||oracle_legacy_rv_setup(&c->layout,c->type,scale));
}
static void init_voice(oracle_reverb_voice *v,const oracle_reverb_controls *c,unsigned enabled,unsigned tails,float dry)
{
    memset(v,0,sizeof *v);v->live=v->target=*c;
    v->ret.hp=c->hp;v->ret.lp=c->lp;
    fx_tail_init(&v->tail);v->tail.enabled=enabled;v->tail.tails=tails;v->tail.dry=dry;
}
void oracle_reverb_reset(oracle_reverb *s)
{
    oracle_reverb_controls c;
    s->active=0;s->retiring=NONE;
    if(prepare(&c,s->raw))init_voice(&s->voice[0],&c,s->enabled,s->tails,1.f);
}
void oracle_reverb_init(oracle_reverb *s)
{
    const unsigned defaults[10]={32,0,60,55,64,0,0,32,64,0};
    memset(s,0,sizeof *s);memcpy(s->raw,defaults,sizeof defaults);s->tails=1;
    oracle_reverb_reset(s);
}
int oracle_reverb_active(const oracle_reverb *s)
{return fx_tail_active(&s->voice[s->active].tail)||s->retiring!=NONE;}
int oracle_reverb_set(oracle_reverb *s,unsigned p,unsigned value)
{
    oracle_reverb_voice *v=&s->voice[s->active];
    if(p==FX_ENABLE){
        if(value>1)return 0;
        if(value&&!fx_tail_active(&v->tail)){
            oracle_reverb_controls c;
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
    if(p>=10||value>127||(p==1&&value>6))return 0;
    if(s->raw[p]==value)return 1;
    {
        unsigned next[10];oracle_reverb_controls c;
        memcpy(next,s->raw,sizeof next);next[p]=value;
        if(!prepare(&c,next))return 0;
        if(p==1||p==3||p==9){
            float dry=v->tail.dry;
            if(fx_tail_active(&v->tail)){
                if(s->retiring!=NONE)return 0;
                (void)fx_tail_set(&v->tail,FX_ENABLE,0);
                s->retiring=s->active;s->active^=1u;v=&s->voice[s->active];
            }
            init_voice(v,&c,s->enabled,s->tails,dry);
        }else v->target=c;
        memcpy(s->raw,next,sizeof next);return 1;
    }
}
static void coeff(legacy_first_order_coeff *a,legacy_first_order_coeff b)
{a->b0=fx_approach(a->b0,b.b0);a->b1=fx_approach(a->b1,b.b1);a->a1=fx_approach(a->a1,b.a1);}
#define SMOOTH(a,b) ((a)=fx_approach((a),(b)))
static legacy_rv_pair tick(oracle_reverb_voice *v,float mono)
{
    oracle_reverb_controls *a=&v->live,*t=&v->target;
    legacy_rv_pair y;
    fx_tail_tick(&v->tail,t->dry);mono*=v->tail.send;
    if(!v->parity){
        float x;
        SMOOTH(a->wet,t->wet);SMOOTH(a->step,t->step);
        SMOOTH(a->dc.phase_step,t->dc.phase_step);SMOOTH(a->dc.damping,t->dc.damping);
        for(unsigned i=0;i<16;i++)SMOOTH(a->dc.gain[i],t->dc.gain[i]);
        SMOOTH(a->cc.time,t->cc.time);SMOOTH(a->cc.damp1,t->cc.damp1);
        SMOOTH(a->cc.damp2,t->cc.damp2);SMOOTH(a->cc.diffusion,t->cc.diffusion);
        for(unsigned i=0;i<7;i++)SMOOTH(a->cc.spring[i],t->cc.spring[i]);
        x=oracle_legacy_rv_pre_tick(&v->pre,mono,a->delay,a->size_gain,1.f);
        if(!a->type)v->held=oracle_legacy_rvd_tick(&v->core.def,&a->dc,x);
        else{v->held=oracle_legacy_rv_core(&v->core.common,&a->layout,&a->cc,x);
             oracle_legacy_rv_post_tick(&v->core.common,&a->cc,a->step);}
    }
    v->parity^=1u;
    coeff(&v->ret.hp,t->hp);coeff(&v->ret.lp,t->lp);
    y=legacy_time_return_tick(&v->ret,(legacy_rv_pair){v->held.a*a->wet,v->held.b*a->wet});
    fx_tail_observe(&v->tail,mono,y.a,y.b,9u*FX_SAMPLE_RATE);
    return (legacy_rv_pair){y.a*v->tail.wet,y.b*v->tail.wet};
}
#undef SMOOTH
int oracle_reverb_process(oracle_reverb *s,fx_block b)
{
    oracle_reverb_voice *v=&s->voice[s->active];
    if(!fx_valid_block(b))return -1;
    if(!oracle_reverb_active(s))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i];
        legacy_rv_pair y={0,0};
        if(fx_tail_active(&v->tail))y=tick(v,.5f*l+.5f*r);
        if(s->retiring!=NONE){
            oracle_reverb_voice *old=&s->voice[s->retiring];
            legacy_rv_pair z=tick(old,0);
            y.a+=z.a;y.b+=z.b;if(!fx_tail_active(&old->tail))s->retiring=NONE;
        }
        b.left[i]=l*v->tail.dry+y.a;b.right[i]=r*v->tail.dry+y.b;
    }
    return 1;
}
