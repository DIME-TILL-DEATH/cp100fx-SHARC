#include "../dsp_fx.h"
#if CP100FX_FX_SLOTS
/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_dsp_utils.h"
#include <string.h>


legacy_biquad legacy_biquad_normalize(float b0,float b1,float b2,
                                                     float a0,float a1,float a2)
{
    legacy_biquad c={b0/a0,b1/a0,b2/a0,-a1/a0,-a2/a0};
    return c;
}

legacy_biquad legacy_peaking(float g,float hz,float q)
{
    float a=powf(10.0f,g*0.025f), w=hz*0.00013089970161672682f;
    float c=cosf(w), alpha=sinf(w)/(2.0f*q);
    return legacy_biquad_normalize(1.0f+alpha*a,-2.0f*c,1.0f-alpha*a,
                                    1.0f+alpha/a,-2.0f*c,1.0f-alpha/a);
}

legacy_biquad legacy_shelf(float g,float hz,float slope,int high)
{
    float a=powf(10.0f,g*0.025f),w=hz*0.00013089970161672682f;
    float c=cosf(w),p=a+1.0f,m=a-1.0f;
    float alpha=0.5f*sinf(w)*sqrtf((a+1.0f/a)*(1.0f/slope-1.0f)+2.0f);
    float t=2.0f*sqrtf(a)*alpha;
    if(high) return legacy_biquad_normalize(a*(p+m*c+t),-2.0f*a*(m+p*c),
              a*(p+m*c-t),p-m*c+t,2.0f*(m-p*c),p-m*c-t);
    return legacy_biquad_normalize(a*(p-m*c+t),2.0f*a*(m-p*c),
              a*(p-m*c-t),p+m*c+t,-2.0f*(m+p*c),p+m*c-t);
}

void legacy_peaking_pack_sharc(legacy_biquad c,float out[5])
{
    out[0]=c.b2; out[1]=c.b1; out[2]=c.b0; out[3]=c.a2; out[4]=c.a1;
}

float legacy_biquad_sample(legacy_biquad c,legacy_biquad_state *s,float x)
{
    float y=c.b0*x+c.b1*s->x1+c.b2*s->x2+c.a1*s->y1+c.a2*s->y2;
    s->x2=s->x1; s->x1=x; s->y2=s->y1; s->y1=y;
    return y;
}

float legacy_df2_tick(legacy_df2_state *s,legacy_biquad c,float x)
{
    float w=(x+s->w2*c.a2)+s->w1*c.a1;
    float y=(s->w2*c.b2+s->w1*c.b1)+w*c.b0;
    s->w2=s->w1;s->w1=w;return y;
}

float legacy_df2_cascade(legacy_df2_state *s,const legacy_biquad *c,unsigned n,float x)
{
    for(unsigned i=0;i<n;i++)x=legacy_df2_tick(&s[i],c[i],x);
    return x;
}

legacy_first_order_coeff legacy_first_order(float cutoff, int highpass)
{
    const float w = 6.283185307f * cutoff;
    const float inv = 1.0f / (96000.0f + w);
    const float b = (highpass ? 96000.0f : w) * inv;
    legacy_first_order_coeff c = {b, highpass ? -b : b, (96000.0f-w)*inv};
    return c;
}

float legacy_first_order_tick(legacy_first_order_state *s,
    legacy_first_order_coeff c, float x)
{
    const float y = c.b0*x + c.b1*s->x1 + c.a1*s->y1;
    s->x1=x;
    s->y1=y;
    return y;
}

float legacy_mod_phase(float phase, float step)
{
    phase += step;
    return phase > 1.0f ? 0.0f : phase;
}

float legacy_mod_triangle(float phase)
{
    float t = 2.0f * phase;
    return t < 1.0f ? t : 2.0f-t;
}

float legacy_mod_ramp(float g, int enabled, float up, float down)
{
    if (enabled) { if (g < 1.0f) g += up; }
    else { if (g > 0.0f) g -= down; if (g < 0.0f) g = 0.0f; }
    return g;
}

float legacy_ctrl_n(uint8_t v) { return (float)v / 127.0f; }

float legacy_ctrl_square(float x) { return x * x; }

float legacy_ctrl_volume(uint8_t v) { return legacy_ctrl_square(legacy_ctrl_n(v)); }

legacy_crossfade_t legacy_mod_mix(uint8_t v)
{
    legacy_crossfade_t g = { v <= 63u ? 1.0f : (127.0f-v)/64.0f,
                            v <= 63u ? (float)v/63.0f : 1.0f };
    return g;
}

float legacy_mod_hpf_argument(uint8_t v) { return 20.0f+980.0f*legacy_ctrl_n(v); }

void legacy_make_lfo_tables(float *sine0,float *sine1,float *sine2,float *bipolar)
{
    const float step=0x1.922148p-14f; /* 38C910A4 */
    for(unsigned i=0;i<LEGACY_LFO_WORDS;i++){
        float s=sinf((float)i*step);
        if(sine0)sine0[i]=.5f*(1.f+s);
        if(sine1)sine1[i]=.5f*(1.f+sinf((float)((i+21845u)&65535u)*step));
        if(sine2)sine2[i]=.5f*(1.f+sinf((float)((i+43690u)&65535u)*step));
        if(bipolar)bipolar[i]=s;
    }
}

/* Compact table spans the old 65536 index domain, including the endpoint.
 * Only initialized before DMA. Linear interpolation preserves phase offsets
 * and modulation shape without allocating four 65536-word tables. */
#define LFO_BITS 10u
#define LFO_SIZE (1u<<LFO_BITS)
#define LFO_SHIFT (16u-LFO_BITS)
static float lfo_table[LFO_SIZE+1u];
void legacy_lfo_prepare(void)
{
    unsigned i;
    const float step=0x1.922148p-14f;
    for(i=0;i<=LFO_SIZE;i++)lfo_table[i]=sinf((float)(i<<LFO_SHIFT)*step);
}
float legacy_lfo_bipolar(unsigned index)
{
    unsigned i=index&65535u,k=i>>LFO_SHIFT;
    float f=(float)(i&((1u<<LFO_SHIFT)-1u))*(1.f/(float)(1u<<LFO_SHIFT));
    return lfo_table[k]+(lfo_table[k+1]-lfo_table[k])*f;
}
float legacy_lfo_normalized(unsigned index)
{return .5f*(1.f+legacy_lfo_bipolar(index));}

#else
typedef int legacy_dsp_utils_disabled;
#endif
