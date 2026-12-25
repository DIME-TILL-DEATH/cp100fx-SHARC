#ifndef LEGACY_TIME_PORTS_H
#define LEGACY_TIME_PORTS_H
#include "legacy_time_runtime.h"
#include "legacy_delay_control.h"

/* Research-only ID7/ID8 adapters and 48 kHz return path. Caller owns state,
 * initialization, serialization and scheduling. No SPI, ISR or production
 * integration; A/B are logical channels, not a physical pin assignment. */
#define LEGACY_TIME_FIR_WORDS 64u
static const float legacy_time_fir_coeff[LEGACY_TIME_FIR_WORDS]={
    -0.000176f,0.000308f,-0.000184f,-0.000300f,0.000885f,-0.001003f,0.000203f,0.001294f,
    -0.002443f,0.001980f,0.000477f,-0.003657f,0.005076f,-0.002757f,-0.002813f,0.008163f,
    -0.008720f,0.002286f,0.008283f,-0.015740f,0.012924f,0.001386f,-0.019551f,0.028219f,
    -0.016911f,-0.012913f,0.044759f,-0.053615f,0.019785f,0.057632f,-0.156220f,0.238720f,
    0.729167f,0.238720f,-0.156220f,0.057632f,0.019785f,-0.053615f,0.044759f,-0.012913f,
    -0.016911f,0.028219f,-0.019551f,0.001386f,0.012924f,-0.015740f,0.008283f,0.002286f,
    -0.008720f,0.008163f,-0.002813f,-0.002757f,0.005076f,-0.003657f,0.000477f,0.001980f,
    -0.002443f,0.001294f,0.000203f,-0.001003f,0.000885f,-0.000300f,-0.000184f,0.000308f
};
typedef struct {float ring[64];unsigned cursor;} legacy_time_fir;
/* SW12542A: replace oldest, advance, accumulate oldest-to-newest. */
static inline float legacy_time_fir_tick(legacy_time_fir *s,float x)
{
    s->ring[s->cursor]=x;s->cursor=(s->cursor+1u)&63u;
    float a=0;
    for(unsigned i=0;i<64;i++)a+=legacy_time_fir_coeff[i]*s->ring[(s->cursor+i)&63u];
    return a;
}
typedef struct {legacy_first_order_state hp,lp;legacy_time_fir fir;} legacy_time_return_channel;
typedef struct {legacy_time_return_channel a,b;legacy_first_order_coeff hp,lp;} legacy_time_return;
static inline float legacy_time_return_one(legacy_time_return_channel *s,const legacy_time_return *c,float x)
{
    x=legacy_first_order_tick(&s->hp,c->hp,x);
    x=legacy_first_order_tick(&s->lp,c->lp,x);
    return legacy_time_fir_tick(&s->fir,x);
}
static inline legacy_rv_pair legacy_time_return_tick(legacy_time_return *s,legacy_rv_pair published)
{
    legacy_rv_pair y;
    y.a=legacy_time_return_one(&s->a,s,published.a);
    y.b=legacy_time_return_one(&s->b,s,published.b);
    return y;
}
/* Explicit mailbox: foreground updates published samples only when actually
 * called. Every ISR frame filters held samples, not alternating zeros. */
typedef struct {legacy_rv_pair send,published;} legacy_time_mailbox;
static inline void legacy_time_capture(legacy_time_mailbox *m,unsigned parity,legacy_rv_pair x)
{if(!parity)m->send=x;}

typedef struct {
    legacy_delay_runtime runtime;
    legacy_delay_state dsp;
    legacy_delay_controls controls;
    legacy_time_return ret;
    legacy_time_mailbox io;
    unsigned mix;
    int enabled,tail_off;
} legacy_delay_port;
/* Explicit API validation, not original out-of-range behavior. Time bytes
 * are high then low, irrespective of MCU enum names. */
static inline int legacy_delay_port_set(legacy_delay_port *p,unsigned pos,uint8_t v)
{
    legacy_delay_controls *c=&p->controls;
    legacy_delay_runtime *r=&p->runtime;
    if(v>127u&&pos!=11u&&pos!=12u)return 0;
    switch(pos){
    case 0:p->mix=v;r->wet=legacy_delay_wet1(v);break;
    case 1:c->feedback=legacy_delay_feedback(v);break;
    case 2:{float f=legacy_delay_lpf_argument(v);c->lp=legacy_delay_filter_coeff(f,0);c->lp_enabled=v!=0;p->ret.lp=legacy_first_order(f,0);break;}
    case 3:{float f=legacy_delay_hpf_argument(v);c->hp=legacy_delay_filter_coeff(f,1);c->hp_enabled=v!=0;p->ret.hp=legacy_first_order(f,1);break;}
    case 4:{legacy_delay_pan_t pan=legacy_delay_pan(v);c->pan1_a=pan.a;c->pan1_b=pan.b;break;}
    case 5:c->second_gain=legacy_delay_wet2(v);break;
    case 6:{legacy_delay_pan_t pan=legacy_delay_pan(v);c->pan2_a=pan.a;c->pan2_b=pan.b;break;}
    case 7:legacy_delay_offset_set(r,c,v);break;
    case 8:r->width=legacy_delay_modulation_amount(v);break;
    case 9:r->step=legacy_delay_modulation_step(v);break;
    case 10:if(v>1)return 0;c->reverse_mode=v;break;
    case 11:legacy_delay_time_high(r,c,v);break;
    case 12:return legacy_delay_time_low(r,&p->dsp,c,v);
    case 13:p->tail_off=v!=0;break;
    default:return 0;
    }
    return 1;
}
static inline void legacy_delay_port_foreground(legacy_delay_port *p,const float sine[LEGACY_DELAY_SINE_WORDS])
{
    p->io.published=legacy_delay_runtime_tick(&p->runtime,&p->dsp,&p->controls,sine,p->io.send.a,p->enabled,p->tail_off);
}
static inline legacy_rv_pair legacy_delay_port_return48(legacy_delay_port *p)
{return legacy_time_return_tick(&p->ret,p->io.published);}
static inline float legacy_delay_port_dry(const legacy_delay_port *p)
{return p->enabled?legacy_rv_dry(p->mix):1.0f;}

typedef struct {
    legacy_rv_runtime runtime;
    legacy_time_return ret;
    legacy_time_mailbox io;
    unsigned mix;
    int enabled,tail_off,override,flag11,flag12;
} legacy_rv_port;
/* Caller must configure valid Size/Time and filter coefficients before first
 * foreground tick. Raw override/alternate/latch are explicit internal state. */
static inline int legacy_rv_port_set(legacy_rv_port *p,unsigned pos,uint8_t v)
{
    legacy_rv_runtime *r=&p->runtime;
    if(v>127u)return 0;
    switch(pos){
    case 0:p->mix=v;r->wet_gain=legacy_rv_wet(v);break;
    case 1:return legacy_rv_runtime_type(r,v);
    case 2:legacy_rv_runtime_time(r,v);break;
    case 3:return legacy_rv_runtime_size(r,v);
    case 4:legacy_rv_runtime_damping(r,v);break;
    case 5:p->ret.lp=legacy_first_order(legacy_delay_lpf_argument(v),0);break;
    case 6:p->ret.hp=legacy_first_order(legacy_delay_hpf_argument(v),1);break;
    case 7:legacy_rv_runtime_detune(r,v);break;
    case 8:legacy_rv_runtime_diffusion(r,v);break;
    case 9:r->delay=129u*v;break;
    case 10:p->tail_off=v!=0;break;
    case 11:p->flag11=v;break;
    case 12:p->flag12=v;break;
    default:return 0;
    }
    return 1;
}
/* ISR1264B6..1264CF: post-ER branch plus independent Delay wet return. */
static inline void legacy_rv_port_capture(legacy_rv_port *p,unsigned parity,legacy_rv_pair post_er,legacy_rv_pair delay_return)
{
    legacy_rv_pair x={post_er.a+delay_return.a,post_er.b+delay_return.b};
    legacy_time_capture(&p->io,parity,x);
}
static inline void legacy_rv_port_foreground(legacy_rv_port *p)
{
    p->io.published=legacy_rv_runtime_tick(&p->runtime,p->io.send.a,p->enabled,p->tail_off,p->override,p->flag11,p->flag12);
}
static inline legacy_rv_pair legacy_rv_port_return48(legacy_rv_port *p)
{return legacy_time_return_tick(&p->ret,p->io.published);}
static inline float legacy_rv_port_dry(const legacy_rv_port *p)
{return p->enabled?legacy_rv_dry(p->mix):1.0f;}
/* ISR126536..126558, explicit B78D8 ramp (producer not reconstructed). */
static inline legacy_rv_pair legacy_time_rv_mix(legacy_rv_pair post_er,legacy_rv_pair delay_return,
    legacy_rv_pair rv_return,float dry,float ramp)
{
    legacy_rv_pair y={post_er.a*dry+delay_return.a+rv_return.a*ramp,
                      post_er.b*dry+delay_return.b+rv_return.b*ramp};
    return y;
}
#endif
