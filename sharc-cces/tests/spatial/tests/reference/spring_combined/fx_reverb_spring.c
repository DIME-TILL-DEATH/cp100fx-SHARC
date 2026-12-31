#include "fx_reverb_spring.h"
#include <string.h>
/* 48k -> 24k anti-alias and zero-insertion reconstruction. Elliptic order
 * 8, 0.1 dB ripple <=9.5 kHz, >=75 dB stopband from 12 kHz (design). */
static const float src[4][5]={
    {0.006011560543f,0.0106585395f,0.006011560543f,-1.062271881f,0.3334587475f},
    {1.f,0.7857101909f,1.f,-0.8643113701f,0.5381227804f},
    {1.f,0.1718540992f,1.f,-0.6685133509f,0.7619824098f},
    {1.f,-0.06001796693f,1.f,-0.5803649432f,0.9281654737f}
};
static float src_tick(spring_core_sos *s,float x)
{
    for(unsigned i=0;i<4;i++){
        const float *c=src[i];float y=c[0]*x+s[i].z1;
        s[i].z1=c[1]*x-c[3]*y+s[i].z2;s[i].z2=c[2]*x-c[4]*y;x=y;
    }
    return x;
}
static float unit(unsigned x){return (float)x/127.f;}
static float decay(unsigned x){float u=unit(x);return .15f+3.85f*u*u;}
static fx_spring_controls controls(const unsigned *r)
{
    float f=1500.f+9500.f*unit(r[FX_SPRING_TONE]);
    fx_spring_controls c={unit(r[FX_SPRING_MIX]),(float)r[FX_SPRING_DWELL]/64.f,
        1.f-expf(-6.28318530718f*f/FX_SAMPLE_RATE),unit(r[FX_SPRING_DRIP]),unit(r[FX_SPRING_TAIL_LEVEL])};
    return c;
}
void fx_reverb_spring_reset(fx_reverb_spring *s)
{
    unsigned mode=s->raw[FX_SPRING_MODE],enable=s->tail.enabled,tails=s->tail.tails;
    s->target=s->live=controls(s->raw);
    (void)spring_core_init(&s->core,mode,mode?s->ir:0,mode?s->n:0,decay(s->raw[FX_SPRING_DECAY]),s->live.drip,s->live.tail);
    memset(s->dec,0,sizeof s->dec);memset(s->interp,0,sizeof s->interp);
    s->parity=s->released=0;s->tone_state=0.f;
    fx_tail_init(&s->tail);s->tail.enabled=enable;s->tail.tails=tails;
}
void fx_reverb_spring_init(fx_reverb_spring *s)
{
    const unsigned defaults[FX_SPRING_PARAMS]={32,0,75,64,100,127,127};
    memset(s,0,sizeof *s);memcpy(s->raw,defaults,sizeof defaults);s->tail.tails=1;
    fx_reverb_spring_reset(s);
}
int fx_reverb_spring_active(const fx_reverb_spring *s){return fx_tail_active(&s->tail);}
int fx_reverb_spring_set_ir(fx_reverb_spring *s,const float *ir,unsigned n)
{
    if(fx_reverb_spring_active(s)||n>SPRING_CORE_IR_MAX||(!ir!=!n))return 0;
    if(!n&&s->raw[FX_SPRING_MODE])return 0;
    for(unsigned i=0;i<n;i++)if(!isfinite(ir[i]))return 0;
    s->ir=ir;s->n=n;fx_reverb_spring_reset(s);return 1;
}
int fx_reverb_spring_set(fx_reverb_spring *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE){
        if(v>1)return 0;
        if(v&&!fx_reverb_spring_active(s))fx_reverb_spring_reset(s);
        if(v)s->released=0;
        return fx_tail_set(&s->tail,p,v);
    }
    if(p==FX_TAILS)return fx_tail_set(&s->tail,p,v);
    if(p==FX_TYPE)p=FX_SPRING_MODE;
    if(p>=FX_SPRING_PARAMS||v>127)return 0;
    if(p==FX_SPRING_MODE){
        if(v>SPRING_CORE_HYBRID||(v&&!s->n))return 0;
        if(v==s->raw[p])return 1;
        if(fx_reverb_spring_active(s))return 0;
        s->raw[p]=v;fx_reverb_spring_reset(s);return 1;
    }
    if(s->raw[p]==v)return 1;
    s->raw[p]=v;s->target=controls(s->raw);
    if(p==FX_SPRING_DECAY)(void)spring_core_set_decay(&s->core,decay(v));
    if(!fx_reverb_spring_active(s))fx_reverb_spring_reset(s);
    return 1;
}
static float tick(fx_reverb_spring *s,float x)
{
    fx_spring_controls *a=&s->live,*t=&s->target;
    a->mix=fx_approach(a->mix,t->mix);a->dwell=fx_approach(a->dwell,t->dwell);
    a->tone=fx_approach(a->tone,t->tone);a->drip=fx_approach(a->drip,t->drip);a->tail=fx_approach(a->tail,t->tail);
    fx_tail_tick(&s->tail,1.f-a->mix);
    float send=x*s->tail.send,filtered=src_tick(s->dec,send*a->dwell),y=0.f;
    if(!s->parity){
        s->core.early_gain=a->drip;s->core.tail_gain=a->tail;
        y=2.f*spring_core_tick(&s->core,filtered);
    }
    s->parity^=1u;
    y=src_tick(s->interp,y);s->tone_state+=a->tone*(y-s->tone_state);
    fx_tail_observe(&s->tail,send,s->tone_state,s->tone_state,FX_SAMPLE_RATE/2u);
    if(!s->tail.enabled&&!s->tail.send&&s->released<12u*FX_SAMPLE_RATE){
        if(++s->released==12u*FX_SAMPLE_RATE)s->tail.forced=1;
    }
    return s->tone_state*a->mix*s->tail.wet;
}
int fx_reverb_spring_process(fx_reverb_spring *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_reverb_spring_active(s))return 0;
    for(unsigned i=0;i<b.frames&&fx_reverb_spring_active(s);i++){
        float l=b.left[i],r=b.right[i],wet=tick(s,l);
        b.left[i]=l*s->tail.dry+wet;b.right[i]=r*s->tail.dry+wet;
    }
    return 1;
}
int fx_reverb_spring_process_mono(fx_reverb_spring *s,float *l,unsigned frames)
{
    if(!l||!frames)return -1;
    if(!fx_reverb_spring_active(s))return 0;
    for(unsigned i=0;i<frames&&fx_reverb_spring_active(s);i++){
        float x=l[i],wet=tick(s,x);l[i]=x*s->tail.dry+wet;
    }
    return 1;
}
