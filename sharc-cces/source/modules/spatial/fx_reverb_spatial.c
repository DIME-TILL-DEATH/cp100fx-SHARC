#include "fx_reverb_spatial.h"
#include "kernels/reverb_fast.h"
#include <string.h>
#define NONE 2u
static int prepare(fx_reverb_spatial_controls *c,const unsigned *raw)
{
    unsigned sz=legacy_rvd_size_word(raw[3]);
    float n=legacy_rv_n(raw[3]),scale=raw[3]==127?6.f:.3f+5.7f*n*n;
    memset(c,0,sizeof *c);
    c->type=raw[1];c->delay=legacy_rv_predelay_ticks((fx_u8)raw[9]);
    c->size_gain=.5f+.01875f*(sz-24u);
    c->dry=legacy_rv_dry(raw[0]);c->wet=legacy_reverb_wet((fx_u8)raw[0]);
    c->step=1.e-7f+3.937007875265408e-7f*raw[7];
    c->cc.time=legacy_reverb_time_control((fx_u8)raw[2]);
    c->cc.damp1=legacy_rv_n(127u-raw[4]);c->cc.damp2=legacy_rv_n(raw[4]);
    c->cc.diffusion=legacy_reverb_diffusion((fx_u8)raw[8]);
    c->cc.width=255.f*scale;
    c->hp=legacy_first_order(legacy_time_hpf_argument((fx_u8)raw[6]),1);
    c->lp=legacy_first_order(legacy_time_lpf_argument((fx_u8)raw[5]),0);
    return legacy_rv_setup(&c->layout,c->type,scale);
}
static void init_voice(fx_reverb_spatial_voice *v,const fx_reverb_spatial_controls *c,unsigned enabled,unsigned tails,float dry)
{
    float *ring=v->core.ring;float *pre=v->pre.ring;
    memset(v,0,sizeof *v);v->core.ring=ring;v->pre.ring=pre;
    memset(ring,0,LEGACY_RV_RING*sizeof(float));memset(pre,0,LEGACY_RV_PRE_WORDS*sizeof(float));v->live=v->target=*c;
    v->ret.hp=c->hp;v->ret.lp=c->lp;
    fx_tail_init(&v->tail);v->tail.enabled=enabled;v->tail.tails=tails;v->tail.dry=dry;
}
void fx_reverb_spatial_reset(fx_reverb_spatial *s)
{
    fx_reverb_spatial_controls c;
    if(fx_reverb_resize_pending(&s->resize))s->raw[3]=s->resize.pending;
    s->resize=(fx_reverb_resize){0};
    s->active=0;s->retiring=NONE;
    if(prepare(&c,s->raw))init_voice(&s->voice[0],&c,s->enabled,s->tails,1.f);
}
int fx_reverb_spatial_init(fx_reverb_spatial *s,float *primary,float *spare,unsigned words_per_voice)
{
    const unsigned defaults[10]={32,1,60,55,64,0,0,32,64,0};
    if(!s||!primary||primary==spare||words_per_voice<fx_reverb_spatial_voice_words)return 0;
    memset(s,0,sizeof *s);
    s->voice[0].core.ring=primary;s->voice[1].core.ring=spare;
    s->voice[0].pre.ring=primary+LEGACY_RV_RING;
    s->voice[1].pre.ring=spare?spare+LEGACY_RV_RING:0;
    memcpy(s->raw,defaults,sizeof defaults);s->tails=1;
    fx_reverb_spatial_reset(s);return 1;
}
int fx_reverb_spatial_active(const fx_reverb_spatial *s)
{return fx_tail_active(&s->voice[s->active].tail)||s->retiring!=NONE||s->resize.phase!=FX_RV_RESIZE_IDLE;}
int fx_reverb_spatial_set(fx_reverb_spatial *s,unsigned p,unsigned value)
{
    fx_reverb_spatial_voice *v=&s->voice[s->active];
    if(p==FX_ENABLE){
        if(value>1)return 0;
        if(fx_reverb_resize_pending(&s->resize)){s->enabled=value;return 1;}
        if(value&&!fx_tail_active(&v->tail)){
            fx_reverb_spatial_controls c;
            if(!prepare(&c,s->raw))return 0;
            float dry=s->resize.phase==FX_RV_RESIZE_RECOVER?v->tail.dry:1.f;
            init_voice(v,&c,0,s->tails,dry);s->resize.phase=FX_RV_RESIZE_IDLE;
        }
        s->enabled=value;return fx_tail_set(&v->tail,p,value);
    }
    if(p==FX_TAILS){
        if(value>1)return 0;
        s->tails=value;(void)fx_tail_set(&v->tail,p,value);
        if(s->retiring!=NONE)(void)fx_tail_set(&s->voice[s->retiring].tail,p,value);
        return 1;
    }
    if(p>=10||value>127||(p==1&&(value<1||value>3)))return 0;
    if(p==3&&fx_reverb_resize_pending(&s->resize)){
        s->resize.pending=value;return 1; /* latest wins, do not restart fade */
    }
    if(s->raw[p]==value)return 1;
    if((p==1||p==9)&&fx_reverb_resize_pending(&s->resize))return 0;
    if(p==3&&(fx_tail_active(&v->tail)||s->retiring!=NONE)){
        fx_reverb_resize_begin(&s->resize,value,v->tail.dry);return 1;
    }
    {
        unsigned next[10];fx_reverb_spatial_controls c;
        memcpy(next,s->raw,sizeof next);next[p]=value;
        if(!prepare(&c,next))return 0;
        if(p==1||p==3||p==9){
            float dry=v->tail.dry;
            if(fx_tail_active(&v->tail)){
                if(s->retiring!=NONE||!s->voice[s->active^1u].core.ring)return 0;
                (void)fx_tail_set(&v->tail,FX_ENABLE,0);
                s->retiring=s->active;s->active^=1u;v=&s->voice[s->active];
            }
            init_voice(v,&c,s->enabled,s->tails,dry);
        }else v->target=c;
        memcpy(s->raw,next,sizeof next);return 1;
    }
}
int fx_reverb_spatial_service_size(fx_reverb_spatial *s)
{
    unsigned next[10];fx_reverb_spatial_controls c;
    if(s->resize.phase!=FX_RV_RESIZE_READY)return 0;
    memcpy(next,s->raw,sizeof next);next[3]=s->resize.pending;
    if(!prepare(&c,next))return -1; /* stay muted; no state mutation */
    init_voice(&s->voice[s->active],&c,s->enabled,s->tails,s->resize.dry);
    s->retiring=NONE;memcpy(s->raw,next,sizeof next);
    s->resize.phase=!s->enabled&&s->resize.dry!=1.f?FX_RV_RESIZE_RECOVER:FX_RV_RESIZE_IDLE;
    return 1;
}
static void coeff(legacy_first_order_coeff *a,legacy_first_order_coeff b)
{a->b0=fx_approach(a->b0,b.b0);a->b1=fx_approach(a->b1,b.b1);a->a1=fx_approach(a->a1,b.a1);}
#define SMOOTH(a,b) ((a)=fx_approach((a),(b)))
static int steady_enabled(const fx_reverb_spatial_voice *v)
{
    const fx_reverb_spatial_controls *a=&v->live,*t=&v->target;
    if(!reverb_enabled_settled(&v->tail,t->dry)||
       !reverb_coeff_settled(v->ret.hp,t->hp)||!reverb_coeff_settled(v->ret.lp,t->lp))return 0;
    if(!(reverb_settled(a->wet,t->wet)&&
       reverb_settled(a->step,t->step)&&
       reverb_settled(a->cc.time,t->cc.time)&&
       reverb_settled(a->cc.damp1,t->cc.damp1)&&
       reverb_settled(a->cc.damp2,t->cc.damp2)&&
       reverb_settled(a->cc.diffusion,t->cc.diffusion)))return 0;
    return 1;
}
static legacy_rv_pair tick(fx_reverb_spatial_voice *v,float mono,int steady)
{
    fx_reverb_spatial_controls *a=&v->live,*t=&v->target;
    legacy_rv_pair y;
    if(!steady)fx_tail_tick(&v->tail,t->dry);
    mono*=v->tail.send;
    if(!v->parity){
        float x;
        if(!steady){
            SMOOTH(a->wet,t->wet);
            SMOOTH(a->step,t->step);SMOOTH(a->cc.time,t->cc.time);
            SMOOTH(a->cc.damp1,t->cc.damp1);SMOOTH(a->cc.damp2,t->cc.damp2);SMOOTH(a->cc.diffusion,t->cc.diffusion);
        }
        x=legacy_rv_pre_tick(&v->pre,mono,a->delay,a->size_gain,1.f);
        v->held=legacy_rv_spatial_core(&v->core,&a->layout,&a->cc,x);
        legacy_rv_post_tick(&v->core,&a->cc,a->step);
    }
    v->parity^=1u;
    if(!steady){coeff(&v->ret.hp,t->hp);coeff(&v->ret.lp,t->lp);}
    y=reverb_return_pair(&v->ret,(legacy_rv_pair){v->held.a*a->wet,v->held.b*a->wet});
    if(!steady)fx_tail_observe(&v->tail,mono,y.a,y.b,9u*FX_SAMPLE_RATE);
    return (legacy_rv_pair){y.a*v->tail.wet,y.b*v->tail.wet};
}
#undef SMOOTH
int fx_reverb_spatial_process(fx_reverb_spatial *s,fx_block b)
{
    fx_reverb_spatial_voice *v=&s->voice[s->active];
    if(!fx_valid_block(b))return -1;
    if(!fx_reverb_spatial_active(s))return 0;
    /* One active, already excited voice with exact fixed-point controls.
     * No resize/retirement dispatch or redundant gain/coeff updates per sample.
     * Small blocks keep the general path, which also serves as a regression reference. */
    if(b.frames>=16u&&s->resize.phase==FX_RV_RESIZE_IDLE&&s->retiring==NONE&&steady_enabled(v)){
        for(unsigned i=0;i<b.frames;i++){
            float l=b.left[i],r=b.right[i];
            legacy_rv_pair y=tick(v,.5f*l+.5f*r,1);
            b.left[i]=l*v->tail.dry+y.a;b.right[i]=r*v->tail.dry+y.b;
        }
        return 1;
    }
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i];
        legacy_rv_pair y={0,0};
        if(s->resize.phase==FX_RV_RESIZE_READY){
            b.left[i]=l*s->resize.dry;b.right[i]=r*s->resize.dry;continue;
        }
        if(s->resize.phase==FX_RV_RESIZE_RECOVER){
            v->tail.dry=fx_tail_step(v->tail.dry,1.f);
            b.left[i]=l*v->tail.dry;b.right[i]=r*v->tail.dry;
            if(v->tail.dry==1.f)s->resize.phase=FX_RV_RESIZE_IDLE;
            continue;
        }
        if(fx_tail_active(&v->tail))y=tick(v,.5f*l+.5f*r,0);
        if(s->retiring!=NONE){
            fx_reverb_spatial_voice *old=&s->voice[s->retiring];
            legacy_rv_pair z=tick(old,0,0);
            y.a+=z.a;y.b+=z.b;if(!fx_tail_active(&old->tail))s->retiring=NONE;
        }
        if(s->resize.phase==FX_RV_RESIZE_FADING){
            float g=fx_reverb_resize_tick(&s->resize);
            b.left[i]=l*s->resize.dry+y.a*g;b.right[i]=r*s->resize.dry+y.b*g;
        }else{
            b.left[i]=l*v->tail.dry+y.a;b.right[i]=r*v->tail.dry+y.b;
        }
    }
    return 1;
}
