#ifndef LEGACY_BIQUAD_DYNAMICS_H
#define LEGACY_BIQUAD_DYNAMICS_H

/* Source-assisted mathematical reference, not a bit-exact port.
 * MONO LDR 8eaf2addc9f3caf84e311ba364ee6e7546ccd4e6.
 * Evidence: docs/legacy_firmware/biquad-dynamics-reconstruction.md.
 * No production includes. Valid GUI tone bytes: 0..127.
 */
#include <math.h>
#include <stdint.h>

typedef struct { float b0,b1,b2,a1,a2; } legacy_biquad;
typedef struct { float x1,x2,y1,y2; } legacy_biquad_state;
typedef struct { float gain_db,hz,q; } legacy_tone_args;

static inline legacy_biquad legacy_biquad_normalize(float b0,float b1,float b2,
                                                     float a0,float a1,float a2)
{
    legacy_biquad c={b0/a0,b1/a0,b2/a0,-a1/a0,-a2/a0};
    return c;
}

static inline legacy_biquad legacy_peaking(float g,float hz,float q)
{
    float a=powf(10.0f,g*0.025f), w=hz*0.00013089970161672682f;
    float c=cosf(w), alpha=sinf(w)/(2.0f*q);
    return legacy_biquad_normalize(1.0f+alpha*a,-2.0f*c,1.0f-alpha*a,
                                    1.0f+alpha/a,-2.0f*c,1.0f-alpha/a);
}

/* Shelf equations are source-assisted; original helper rounding is open. */
static inline legacy_biquad legacy_shelf(float g,float hz,float slope,int high)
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

/* 12906A writes this order, not the CMSIS order. */
static inline void legacy_peaking_pack_sharc(legacy_biquad c,float out[5])
{
    out[0]=c.b2; out[1]=c.b1; out[2]=c.b0; out[3]=c.a2; out[4]=c.a1;
}

/* Equivalent direct-form mathematical reference, not original state layout. */
static inline float legacy_biquad_sample(legacy_biquad c,legacy_biquad_state *s,float x)
{
    float y=c.b0*x+c.b1*s->x1+c.b2*s->x2+c.a1*s->y1+c.a2*s->y2;
    s->x2=s->x1; s->x1=x; s->y2=s->y1; s->y1=y;
    return y;
}

/* Six Preamp sections in coefficient memory order C00A6,AB,B0,B5,BA,BF.
 * Args only: actual processing order and other nonlinear stages not implied. */
static inline void legacy_preamp_tone(uint8_t low,uint8_t mid,uint8_t high,legacy_tone_args a[6])
{
    float l=low,m=mid,h=high;
    a[0]=(legacy_tone_args){l<64?l*(19.0f/63.0f)-12.0f:7.0f+(l-63.0f)*(2.0f/64.0f),78.0f,0.39f};
    a[1]=(legacy_tone_args){h<64?-h*(4.0f/63.0f):-4.0f-(h-63.0f)/64.0f,
                            h<64?602.0f:366.0f+(127.0f-h)*(236.0f/63.0f),0.71f};
    a[2]=(legacy_tone_args){h<64?h*(8.0f/63.0f)-2.0f:6.0f+(h-63.0f)*(2.0f/64.0f),1920.0f,0.3f};
    a[3]=(legacy_tone_args){h<64?h*(16.11f/63.0f):16.11f+(h-63.0f)*(9.764f/64.0f),6000.0f,0.3f};
    a[4]=(legacy_tone_args){m<64?0.0f:(m-63.0f)*(6.0f/64.0f),460.0f,0.49f};
    a[5]=(legacy_tone_args){m<64?m*(6.0f/63.0f)-6.0f:(m-63.0f)*(3.0f/64.0f),m<64?604.0f:800.0f,m<64?1.1f:0.44f};
}

/* 126C95..126CD5. Threshold and output are already converted dB arguments. */
static inline float legacy_compressor_makeup(float threshold_db,float ratio_makeup,float output_db)
{
    float makeup_db=-threshold_db+threshold_db/ratio_makeup;
    return (expf(output_db*0.115129254f)*expf(makeup_db*0.115129254f))*0.007f;
}

typedef struct { float envelope_db; } legacy_compressor_state;
static inline void legacy_compressor_reset(legacy_compressor_state *s) { s->envelope_db=1e-25f; }

/* 126D79..126DD5; coefficient selection and offset verified in LDR.
 * libm and float arithmetic replace legacy helper/40-bit register behavior. */
static inline float legacy_compressor_sample(legacy_compressor_state *s,float x,
    float threshold_db,float slope,float attack,float release,float output_gain)
{
    const float eps=1e-25f;
    float db=logf(fabsf(x)+eps)*8.685889244f;
    float target=fmaxf(db-threshold_db,0.0f)+eps;
    float k=s->envelope_db>=target?release:attack;
    s->envelope_db=target+k*(s->envelope_db-target);
    float reduction=(s->envelope_db-eps)*(slope-1.0f);
    return x*(expf(reduction*0.115129254f)*output_gain);
}

/* 1261D8..126203 / 126724..12673A; isolated static transfer only. */
static inline float legacy_amp_clip(float x)
{
    float a=fabsf(x);
    if(a<0.1618f) a*=4.294115f;
    else { float d=a-0.11f; a=0.81f*(d/(fabsf(d)+0.033f))+0.2f; }
    return copysignf(a,x);
}

/* 126693..1266E4; final limiter, not the complete output gain path. */
static inline float legacy_output_clip(float x)
{
    float a=fabsf(x);
    if(a>0.9486f) { float d=a-0.91838997f; return copysignf(0.98f*(d/(fabsf(d)+0.001f)),x); }
    return x;
}
#endif
