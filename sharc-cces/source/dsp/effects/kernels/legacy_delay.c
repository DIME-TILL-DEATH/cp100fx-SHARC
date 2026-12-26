/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_delay.h"
#include <string.h>


float legacy_delay_square(float x)
{
    return x * x;
}

float legacy_delay_wet1(uint8_t v)
{
    return v > 63u ? 1.0f : legacy_delay_square((float)v / 63.0f);
}

float legacy_delay_feedback(uint8_t v)
{
    return (float)v * 0.007874015718698502f;
}

float legacy_delay_wet2(uint8_t v)
{
    return legacy_delay_feedback(v);
}

legacy_delay_pan_t legacy_delay_pan(uint8_t v)
{
    const float k = 0.01587301678955555f;
    legacy_delay_pan_t p = {
        v >= 63u ? 1.0f : (float)v * k,
        v <= 63u ? 1.0f : (float)(127u - v) * k
    };
    return p;
}

float legacy_delay_lpf_argument(uint8_t v)
{
    return 1000.0f + 19000.0f * legacy_delay_square((float)(127u - v) / 127.0f);
}

float legacy_delay_hpf_argument(uint8_t v)
{
    return 20.0f + 980.0f * legacy_delay_square((float)v / 127.0f);
}

float legacy_delay_modulation_amount(uint8_t v)
{
    return 510.0f * legacy_delay_square((float)v / 127.0f);
}

float legacy_delay_modulation_step(uint8_t v)
{
    return 0.00001f + 0.0002f * legacy_delay_square((float)v / 127.0f);
}

uint32_t legacy_delay_time_ticks(uint16_t ms)
{
    return 24u * (uint32_t)ms;
}

uint32_t legacy_delay_tap_reload(uint16_t ms)
{
    return 2u * legacy_delay_time_ticks(ms);
}

legacy_first_order_coeff legacy_delay_filter_coeff(float cutoff, int highpass)
{
    const float w=6.283185307f*cutoff;
    const float inv=1.0f/(48000.0f+w);
    const float b=(highpass?48000.0f:w)*inv;
    legacy_first_order_coeff c={b,highpass?-b:b,(48000.0f-w)*inv};
    return c;
}

float legacy_delay_read_pair(const legacy_delay_state *s,
    uint32_t period, uint32_t position, float fraction)
{
    const uint32_t i=position%period;
    const uint32_t j=(i+1u==period)?0u:i+1u;
    return s->ring[i]*(1.0f-fraction)+s->ring[j]*fraction;
}

float legacy_delay_reverse_sample(const legacy_delay_state *s,
    uint32_t period)
{
    const uint32_t r=s->reverse, w=s->forward;
    const uint32_t gap=w>r?w-r:r-w;
    float y=s->ring[r];
    if(gap<=128u) y*=((float)gap)*(1.0f/128.0f);
    if(r<128u) y*=((float)r)*(1.0f/127.0f);
    /* Preserve unsigned N-128 comparison on original short periods. */
    if(r>period-128u) y*=((float)(period-r))*(1.0f/128.0f);
    return y;
}

float legacy_delay_feedback_original(legacy_delay_state *s,
    const legacy_delay_controls *c, float forward, float selected)
{
    float y=forward;
    if(c->hp_enabled) y=legacy_first_order_tick(&s->hp,c->hp,selected);
    if(c->lp_enabled) y=legacy_first_order_tick(&s->lp,c->lp,selected);
    return y;
}

float legacy_delay_feedback_corrected(legacy_delay_state *s,
    const legacy_delay_controls *c, float forward, float selected)
{
    /* Preserve original no-filter and single-filter behavior. Only when
     * both are on does LPF consume the HPF output rather than raw selected.
     */
    float y=forward;
    if(c->hp_enabled) y=legacy_first_order_tick(&s->hp,c->hp,selected);
    if(c->lp_enabled)
        y=legacy_first_order_tick(&s->lp,c->lp,c->hp_enabled?y:selected);
    return y;
}

legacy_delay_result legacy_delay_core_impl(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction,
    int original_overwrite)
{
    legacy_delay_result out;
    const uint32_t n=c->period;
    out.reverse_sample=legacy_delay_reverse_sample(s,n);
    const float forward=legacy_delay_read_pair(s,n,position,fraction);
    out.first=c->reverse_mode?out.reverse_sample:forward;
    out.feedback_sample=original_overwrite?
        legacy_delay_feedback_original(s,c,forward,out.first):
        legacy_delay_feedback_corrected(s,c,forward,out.first);
    out.second=legacy_delay_read_pair(s,n,(position%n)+c->second_offset,fraction);
    if(c->second_offset==0u || c->second_offset==n) out.second=0.0f;
    out.a=out.first*c->pan1_a+(out.second*c->pan2_a)*c->second_gain;
    out.b=out.first*c->pan1_b+(out.second*c->pan2_b)*c->second_gain;
    out.written=x*c->input_gain+out.feedback_sample*c->feedback;
    s->ring[s->forward]=out.written;
    if(++s->forward>=n) s->forward=0;
    if(s->reverse==0u) s->reverse=n;
    --s->reverse;
    return out;
}

legacy_delay_result legacy_delay_core_tick(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction)
{
    return legacy_delay_core_impl(s,c,x,position,fraction,0);
}

legacy_delay_result legacy_delay_core_tick_original(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction)
{
    return legacy_delay_core_impl(s,c,x,position,fraction,1);
}

int legacy_delay_port_set(legacy_delay_port *p,unsigned pos,uint8_t v)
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

void legacy_delay_port_foreground(legacy_delay_port *p,const float sine[LEGACY_DELAY_SINE_WORDS])
{
    p->io.published=legacy_delay_runtime_tick(&p->runtime,&p->dsp,&p->controls,sine,p->io.send.a,p->enabled,p->tail_off);
}

legacy_rv_pair legacy_delay_port_return48(legacy_delay_port *p)
{return legacy_time_return_tick(&p->ret,p->io.published);}

float legacy_delay_port_dry(const legacy_delay_port *p)
{return p->enabled?legacy_rv_dry(p->mix):1.0f;}

void legacy_delay_make_sine(float table[LEGACY_DELAY_SINE_WORDS])
{
    for(unsigned i=0;i<LEGACY_DELAY_SINE_WORDS;i++)table[i]=.5f*(1.0f+sinf((float)i*9.587526437826455e-5f));
}

unsigned legacy_delay_offset_ticks(unsigned period,unsigned v)
{
    const float inv=0.007874015718698502f;
    float q=(float)period*inv;
    q-=((q*127.0f)-(float)period)*inv;
    return (unsigned)((float)v*q);
}

void legacy_delay_offset_set(legacy_delay_runtime *r,legacy_delay_controls *c,unsigned v)
{r->offset_wire=v;c->second_offset=legacy_delay_offset_ticks(c->period,v);}

void legacy_delay_time_high(legacy_delay_runtime *r,legacy_delay_controls *c,uint8_t high)
{r->hold=1;c->period=(unsigned)high<<8;}

int legacy_delay_time_low(legacy_delay_runtime *r,legacy_delay_state *s,legacy_delay_controls *c,uint8_t low)
{
    if(!r->hold)return 0;
    unsigned ms=c->period+low;
    if(ms<1||ms>2730)return 0;
    c->period=24u*ms;c->second_offset=legacy_delay_offset_ticks(c->period,r->offset_wire);
    if(c->reverse_mode)memset(s->ring,0,sizeof s->ring);
    s->reverse=0;r->hold=0;return 1;
}

legacy_rv_pair legacy_delay_runtime_tick(legacy_delay_runtime *r,legacy_delay_state *s,
    legacy_delay_controls *c,const float sine[LEGACY_DELAY_SINE_WORDS],float x,int enabled,int tail_off)
{
    r->phase+=r->step;if(r->phase>1)r->phase=0;
    unsigned i=(unsigned)(r->phase*65535.0f);
    float pos=(float)s->forward+r->width*(sine?sine[i]:legacy_lfo_normalized(i));unsigned k=(unsigned)pos;
    if(!r->hold){legacy_delay_result y=legacy_delay_core_tick(s,c,x,k,pos-k);r->raw_a=y.a;r->raw_b=y.b;}
    legacy_rv_pair y={r->raw_a*r->wet*r->tail,r->raw_b*r->wet*r->tail};
    if(legacy_time_normal_fade(&c->input_gain,&r->tail,enabled,tail_off))memset(s->ring,0,sizeof s->ring);
    return y;
}
