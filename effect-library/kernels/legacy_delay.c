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

float legacy_delay_lpf_argument(uint8_t v){return legacy_time_lpf_argument(v);}

float legacy_delay_hpf_argument(uint8_t v){return legacy_time_hpf_argument(v);}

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

legacy_delay_result legacy_delay_core_tick(legacy_delay_state *s,
    const legacy_delay_controls *c, float x, uint32_t position, float fraction)
{
    legacy_delay_result out;
    const uint32_t n=c->period;
    out.reverse_sample=legacy_delay_reverse_sample(s,n);
    const float forward=legacy_delay_read_pair(s,n,position,fraction);
    out.first=c->reverse_mode?out.reverse_sample:forward;
    out.feedback_sample=legacy_delay_feedback_corrected(s,c,forward,out.first);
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

unsigned legacy_delay_offset_ticks(unsigned period,unsigned v)
{
    const float inv=0.007874015718698502f;
    float q=(float)period*inv;
    q-=((q*127.0f)-(float)period)*inv;
    return (unsigned)((float)v*q);
}

