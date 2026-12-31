#include "fx_delay.h"
#include <string.h>
#define NONE 2u
static fx_delay_controls prepare(const unsigned *r,unsigned ms)
{
    fx_delay_controls c={0};
    legacy_delay_pan_t p=legacy_delay_pan((fx_u8)r[4]);
    float f;
    c.c.period=24u*ms;c.c.second_offset=legacy_delay_offset_ticks(c.c.period,r[7]);
    c.c.pan1_a=p.a;c.c.pan1_b=p.b;p=legacy_delay_pan((fx_u8)r[6]);
    c.c.pan2_a=p.a;c.c.pan2_b=p.b;c.c.second_gain=legacy_delay_wet2((fx_u8)r[5]);
    c.c.feedback=fminf(.999f,legacy_delay_feedback((fx_u8)r[1]));
    c.c.input_gain=1;c.c.reverse_mode=(int)r[10];
    c.c.hp_enabled=c.c.lp_enabled=1;
    f=legacy_delay_hpf_argument((fx_u8)r[3]);c.hp=legacy_first_order(f,1);
    c.c.hp=r[3]?legacy_delay_filter_coeff(f,1):(legacy_first_order_coeff){1,0,0};
    f=legacy_delay_lpf_argument((fx_u8)r[2]);c.lp=legacy_first_order(f,0);
    c.c.lp=r[2]?legacy_delay_filter_coeff(f,0):(legacy_first_order_coeff){1,0,0};
    c.dry=legacy_rv_dry(r[0]);c.wet=legacy_delay_wet1((fx_u8)r[0]);
    c.width=legacy_delay_modulation_amount((fx_u8)r[8]);c.step=legacy_delay_modulation_step((fx_u8)r[9]);
    return c;
}
static void init_voice(fx_delay_voice *v,fx_delay_controls c,unsigned enabled,unsigned tails,float dry)
{
    float *ring=v->dsp.ring;
    memset(v,0,sizeof *v);v->dsp.ring=ring;
    memset(ring,0,LEGACY_DELAY_RING_WORDS*sizeof(float));v->live=v->target=c;v->ret.hp=c.hp;v->ret.lp=c.lp;
    fx_delay_heads_init(&v->heads,c.c.period,c.c.second_offset);
    fx_tail_init(&v->tail);v->tail.dry=dry;v->tail.tails=tails;v->tail.enabled=enabled;
}
void fx_delay_reset(fx_delay *s)
{
    s->active=0;s->retiring=NONE;
    init_voice(&s->voice[0],prepare(s->raw,s->ms),s->enabled,s->tails,1.f);
}
int fx_delay_init(fx_delay *s,float *primary,float *spare,unsigned words_per_voice)
{
    const unsigned defaults[11]={32,48,0,0,63,0,63,64,0,0,0};
    if(!s||!primary||primary==spare||words_per_voice<fx_delay_voice_words)return 0;
    memset(s,0,sizeof *s);
    s->voice[0].dsp.ring=primary;s->voice[1].dsp.ring=spare;
    memcpy(s->raw,defaults,sizeof defaults);s->ms=400;s->tails=1;
    fx_delay_reset(s);return 1;
}
int fx_delay_active(const fx_delay *s)
{return fx_tail_active(&s->voice[s->active].tail)||s->retiring!=NONE;}
static void stop(fx_delay_voice *v,unsigned tails)
{(void)fx_tail_set(&v->tail,FX_TAILS,tails);(void)fx_tail_set(&v->tail,FX_ENABLE,0);}
int fx_delay_set(fx_delay *s,unsigned p,unsigned value)
{
    fx_delay_voice *v=&s->voice[s->active];
    if(p==FX_ENABLE){
        if(value>1)return 0;
        if(value&&!fx_tail_active(&v->tail))init_voice(v,prepare(s->raw,s->ms),0,s->tails,1.f);
        s->enabled=value;return fx_tail_set(&v->tail,p,value);
    }
    if(p==FX_TAILS){
        if(value>1)return 0;
        s->tails=value;(void)fx_tail_set(&v->tail,p,value);
        if(s->retiring!=NONE)(void)fx_tail_set(&s->voice[s->retiring].tail,p,value);
        return 1;
    }
    {
        unsigned next[11],ms=s->ms,structural;
        fx_delay_controls c;
        memcpy(next,s->raw,sizeof next);
        if(p==FX_TIME_MS){if(!value||value>2730)return 0;ms=value;}
        else{if(p>=11||value>127||(p==10&&value>1))return 0;next[p]=value;}
        c=prepare(next,ms);
        structural=next[10]!=s->raw[10]||(next[10]&&(ms!=s->ms||next[7]!=s->raw[7]));
        if(structural){
            float dry=v->tail.dry;
            if(fx_tail_active(&v->tail)){
                if(s->retiring!=NONE||!s->voice[s->active^1u].dsp.ring)return 0;
                stop(v,s->tails);s->retiring=s->active;s->active^=1u;v=&s->voice[s->active];
            }
            init_voice(v,c,s->enabled,s->tails,dry);
        }else{
            v->target=c;
            if(!c.c.reverse_mode)fx_delay_heads_request(&v->heads,c.c.period,c.c.second_offset);
        }
        memcpy(s->raw,next,sizeof next);s->ms=ms;return 1;
    }
}
static void coeff(legacy_first_order_coeff *a,legacy_first_order_coeff b)
{a->b0=fx_approach(a->b0,b.b0);a->b1=fx_approach(a->b1,b.b1);a->a1=fx_approach(a->a1,b.a1);}
#define SMOOTH(a,b) ((a)=fx_approach((a),(b)))
static legacy_rv_pair tick(fx_delay_voice *v,float mono)
{
    fx_delay_controls *a=&v->live,*t=&v->target;
    legacy_delay_controls *k=&a->c;
    legacy_rv_pair y;
    fx_tail_tick(&v->tail,t->dry);mono*=v->tail.send;
    if(!v->parity){
        float mod;
        SMOOTH(k->feedback,t->c.feedback);SMOOTH(k->second_gain,t->c.second_gain);
        SMOOTH(k->pan1_a,t->c.pan1_a);SMOOTH(k->pan1_b,t->c.pan1_b);
        SMOOTH(k->pan2_a,t->c.pan2_a);SMOOTH(k->pan2_b,t->c.pan2_b);
        coeff(&k->hp,t->c.hp);coeff(&k->lp,t->c.lp);
        SMOOTH(a->width,t->width);SMOOTH(a->step,t->step);SMOOTH(a->wet,t->wet);
        v->phase+=a->step;if(v->phase>1.f)v->phase-=1.f;
        mod=a->width*legacy_lfo_normalized((unsigned)(v->phase*65535.f));
        if(k->reverse_mode){
            float pos=(float)v->dsp.forward+mod;unsigned i=(unsigned)pos;
            legacy_delay_result r=legacy_delay_core_tick(&v->dsp,k,mono,i,pos-i);
            v->held=(legacy_rv_pair){r.a*a->wet,r.b*a->wet};
        }else{
            legacy_rv_pair z=fx_delay_heads_read(&v->heads,&v->dsp,mod);
            float fb=legacy_first_order_tick(&v->dsp.hp,k->hp,z.a);
            fb=legacy_first_order_tick(&v->dsp.lp,k->lp,fb);
            v->dsp.ring[v->dsp.forward]=mono+fb*k->feedback;
            v->dsp.forward=(v->dsp.forward+1u)&65535u;
            v->held=(legacy_rv_pair){(z.a*k->pan1_a+z.b*k->pan2_a*k->second_gain)*a->wet,
                                    (z.a*k->pan1_b+z.b*k->pan2_b*k->second_gain)*a->wet};
        }
    }
    v->parity^=1u;
    coeff(&v->ret.hp,t->hp);coeff(&v->ret.lp,t->lp);
    y=legacy_time_return_tick(&v->ret,v->held);
    fx_tail_observe(&v->tail,mono,y.a,y.b,3u*FX_SAMPLE_RATE);
    return (legacy_rv_pair){y.a*v->tail.wet,y.b*v->tail.wet};
}
#undef SMOOTH
int fx_delay_process(fx_delay *s,fx_block b)
{
    fx_delay_voice *v=&s->voice[s->active];
    if(!fx_valid_block(b))return -1;
    if(!fx_delay_active(s))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i];
        legacy_rv_pair y={0,0};
        if(fx_tail_active(&v->tail))y=tick(v,.5f*l+.5f*r);
        if(s->retiring!=NONE){
            fx_delay_voice *old=&s->voice[s->retiring];
            legacy_rv_pair z=tick(old,0);
            y.a+=z.a;y.b+=z.b;if(!fx_tail_active(&old->tail))s->retiring=NONE;
        }
        b.left[i]=l*v->tail.dry+y.a;b.right[i]=r*v->tail.dry+y.b;
    }
    return 1;
}
