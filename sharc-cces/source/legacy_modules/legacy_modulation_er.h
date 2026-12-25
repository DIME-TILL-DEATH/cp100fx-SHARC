#ifndef LEGACY_MODULATION_ER_H
#define LEGACY_MODULATION_ER_H

/* Isolated MONO reference. See modulation-er-reconstruction.md.
 * FL/PH source-assisted core; ER core checked against a limited VISA interpreter.
 * No production includes, original trig table generation or bit-exact claim.
 */
#include "legacy_filter_dynamics.h"
#include <stdint.h>
#include <math.h>

static inline float legacy_mod_phase(float phase, float step)
{
    phase += step;
    return phase > 1.0f ? 0.0f : phase;
}
static inline float legacy_mod_triangle(float phase)
{
    float t = 2.0f * phase;
    return t < 1.0f ? t : 2.0f-t;
}
static inline float legacy_mod_ramp(float g, int enabled, float up, float down)
{
    if (enabled) { if (g < 1.0f) g += up; }
    else { if (g > 0.0f) g -= down; if (g < 0.0f) g = 0.0f; }
    return g;
}

typedef struct {
    float ring[2048], phase, feedback_sample, ramp;
    unsigned cursor;
    legacy_first_order_state hpf;
} legacy_flanger_state;

/* The supplied sine table has 65536 normalized entries. Triangle needs no table.
 * Parameters are already-converted state values, valid nonnegative width/delay.
 */
static inline float legacy_flanger_tick(legacy_flanger_state *s, float x,
    legacy_first_order_coeff hp, float step, float width, unsigned delay,
    float feedback, float dry, float wet, int sine, const float *table, int enabled)
{
    float in = legacy_first_order_tick(&s->hpf,hp,x);
    s->phase = legacy_mod_phase(s->phase,step);
    s->ring[s->cursor] = in + s->feedback_sample*feedback;
    float lfo = sine ? table[(unsigned)(65535.0f*s->phase)] : legacy_mod_triangle(s->phase);
    float offset = lfo*width;
    unsigned n = (unsigned)offset;
    float frac = offset-(float)n;
    unsigned i = (s->cursor+n+delay)&2047u;
    s->feedback_sample = s->ring[i]*(1.0f-frac)+s->ring[(i+1)&2047u]*frac;
    s->cursor = (s->cursor-1u)&2047u;
    float y = enabled ? x*dry+s->feedback_sample*wet*s->ramp : x;
    s->ramp = legacy_mod_ramp(s->ramp,enabled,0.01f,0.01f);
    return y;
}

typedef struct {
    float stage[12], phase, feedback_sample, ramp;
    legacy_first_order_state hpf;
} legacy_phaser_state;

/* SW12A266: raw wire 0..4 -> 3..7 loop iterations, plus one fixed section.
 * UI text uses 4+2*v instead; preserve wire behavior.
 */
static inline unsigned legacy_phaser_stages(uint8_t v) { return 4u+v; }
static inline float legacy_phaser_coefficient(float phase, float width, float center)
{
    float t = 0.99f*(legacy_mod_triangle(phase)*width);
    return fmaxf(0.0f,fminf(0.99f,center-t*t));
}
static inline float legacy_phaser_tick(legacy_phaser_state *s, float x,
    legacy_first_order_coeff hp, float step, float width, float center,
    unsigned stages, float feedback, float dry, float wet, int enabled)
{
    float in=legacy_first_order_tick(&s->hpf,hp,x);
    s->phase=legacy_mod_phase(s->phase,step);
    float a=legacy_phaser_coefficient(s->phase,width,center);
    float u=in+s->feedback_sample*feedback;
    for (unsigned i=0;i<stages;i++) {
        float y=s->stage[i]-a*u;
        s->stage[i]=u+a*y;
        u=y;
    }
    s->feedback_sample=u;
    float y=enabled?x*dry+u*wet*s->ramp:x;
    s->ramp=legacy_mod_ramp(s->ramp,enabled,0.01f,0.01f);
    return y;
}

static const uint16_t legacy_er_base_taps[30]={
    98,767,1226,1307,1530,1927,2210,2379,2724,2807,2930,3143,3248,3508,3638,
    543,862,1029,1593,1731,1852,2215,2229,2461,2676,2893,3010,3149,3431,3523
};
static const uint8_t legacy_er_weights[2][15]={
    {17,14,7,11,11,6,5,8,4,4,7,4,4,3,3},
    {15,13,12,6,10,6,8,5,5,4,4,4,4,6,3}
};
typedef struct { float ring[16384], ramp; unsigned cursor; uint16_t taps[30]; } legacy_er_state;
typedef struct { float a,b; } legacy_er_pair;
static inline void legacy_er_set_scale(legacy_er_state *s,float scale)
{
    for (unsigned i=0;i<30;i++) s->taps[i]=(uint16_t)(legacy_er_base_taps[i]*scale);
}
static inline void legacy_er_set_size(legacy_er_state *s,uint8_t v)
{
    legacy_er_set_scale(s,0.3f+0.0002560605062f*(float)((unsigned)v*v));
}
static inline float legacy_er_read(const legacy_er_state *s,unsigned offset)
{
    return s->ring[(s->cursor+offset)&16383u];
}
static inline void legacy_er_write(legacy_er_state *s,unsigned offset,float x)
{
    s->ring[(s->cursor+offset)&16383u]=x;
}
/* SW12764F..1278DF, mathematical order; parallel SHARC summation differs. */
static inline legacy_er_pair legacy_er_core(legacy_er_state *s,float x)
{
    static const unsigned r[3]={16240,16320,16370}, w[3]={16137,16241,16321};
    const float g=89.0f/127.0f;
    for (unsigned i=0;i<3;i++) {
        x-=g*legacy_er_read(s,r[i]);
        legacy_er_write(s,w[i],x);
        x=x*g+legacy_er_read(s,r[i]);
    }
    legacy_er_write(s,2,x);
    float out[2];
    for (unsigned ch=0;ch<2;ch++) {
        float a=0;
        for (unsigned i=0;i<15;i++) a+=legacy_er_read(s,s->taps[15*ch+i])*(legacy_er_weights[ch][i]/127.0f);
        legacy_er_write(s,16377,a);
        a=a*(39.0f/127.0f)+legacy_er_read(s,ch?16375u:16372u)*(98.0f/127.0f);
        legacy_er_write(s,ch?16374u:16371u,a);
        a+=a;
        legacy_er_write(s,16377,a);
        out[ch]=a+a*(64.0f/127.0f);
    }
    s->cursor=(s->cursor-1u)&16383u;
    legacy_er_pair y={out[0],out[1]};
    return y;
}
/* SW12790D wrapper consumes one mono input, publishes two wet outputs. */
static inline legacy_er_pair legacy_er_tick(legacy_er_state *s,float x,float wet,int enabled)
{
    legacy_er_pair y=legacy_er_core(s,x);
    y.a=y.a*wet*s->ramp; y.b=y.b*wet*s->ramp;
    s->ramp=legacy_mod_ramp(s->ramp,enabled,0.001f,0.01f);
    return y;
}
#endif
