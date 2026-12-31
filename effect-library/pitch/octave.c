/* Adapted from Steven Schulteis, Terrarium Poly Octave (MIT).
 * Upstream bc7ddf35362cf4b0e9d46b77bc21e490f79f9ed1, util/BandShifter.h,
 * OctaveGenerator.h, Multirate.h, FastSqrt.h. See LICENSE.terrarium.
 * Streaming C99 port with explicit storage, two voices; no Daisy/Q dependency. */
#include "octave.h"
#include <string.h>
#define PI 3.14159265358979323846
static double center(int n){return 480.*pow(2.,.027*n)-420.;}
static void init_band(octave_band *b,int n)
{
    double f=center(n),a=center(n+1)-f,z=f-center(n-1);
    double bw=2.*a*z/(a+z), w0=PI*bw/8000.,w1=2.*PI*f/8000.;
    double c=cos(w0),v=sqrt(2.)*sin(w0)*.5,den=1.+v,g=(1.-c)/(2.*den);
    double cr=cos(w1),ci=sin(w1),cr2=cos(2.*w1),ci2=sin(2.*w1);
    b->d0=(float)g;
    b->d1r=(float)(2.*g*cr); b->d1i=(float)(2.*g*ci);
    b->d2r=(float)(g*cr2); b->d2i=(float)(g*ci2);
    b->c1r=(float)(-2.*c*cr/den); b->c1i=(float)(-2.*c*ci/den);
    b->c2r=(float)((1.-v)*cr2/den); b->c2i=(float)((1.-v)*ci2/den);
    b->sign=1.f;
}
static float invsqrt(float x)
{
    union {float f;uint32_t u;} a;
    a.f=x; a.u=0x5F1FFFF9u-(a.u>>1);
    return a.f*(.703952253f*(2.38924456f-x*a.f*a.f));
}
static float approx_sqrt(float x){return x>0.f?x*invsqrt(x):0.f;}
static void band_tick(octave_band *b,float x,float *up,float *down)
{
    float a=b->s2r+b->d0*x, j=b->s2i;
    float e,inv,v;
    b->s2r=b->s1r+b->d1r*x-b->c1r*a+b->c1i*j;
    b->s2i=b->s1i+b->d1i*x-b->c1r*j-b->c1i*a;
    b->s1r=b->d2r*x-b->c2r*a+b->c2i*j;
    b->s1i=b->d2i*x-b->c2r*j-b->c2i*a;
    if(a<0.f && ((j<0.f)!=(b->prev_i<0.f))) b->sign=-b->sign;
    b->prev_i=j;
    e=a*a+j*j;
    if(e<1.e-24f) return;
    inv=invsqrt(e);
    *up+=(a*a-j*j)*inv;
    /* Real part of signed magnitude-preserving complex square root.
     * Algebraically equivalent to phase halving; shared inverse root.
     * Clamp to avoid negative radicand from inverse-root approximation. */
    v=.5f*(1.f+a*inv);
    *down+=b->sign*(e*inv)*approx_sqrt(v);
}
static void push(float *buf,unsigned *pos,unsigned mask,float x)
{*pos=(*pos-1u)&mask;buf[*pos]=x;}
static float tap(const float *buf,unsigned pos,unsigned mask,unsigned n)
{return buf[(pos+n)&mask];}

/* FIR coefficients and delay offsets from upstream Multirate.h.
 * Decimate 3 then 2, interpolate 2 then 3. */
static float dec1(const poly_octave *s)
{
        // 48000 Hz sample rate
        // 0-1800 Hz pass band (3 dB ripple)
        // 8000-24000 Hz stop band (-80 dB)
        return
            0.000066177472224418f * (tap(s->d1,s->dp1,31u,11u) + tap(s->d1,s->dp1,31u,31u)) +
            0.0009613901552378511f * (tap(s->d1,s->dp1,31u,12u) + tap(s->d1,s->dp1,31u,30u)) +
            0.003835090815380887f * (tap(s->d1,s->dp1,31u,13u) + tap(s->d1,s->dp1,31u,29u)) +
            0.010496532623165526f * (tap(s->d1,s->dp1,31u,14u) + tap(s->d1,s->dp1,31u,28u)) +
            0.02272703591356282f * (tap(s->d1,s->dp1,31u,15u) + tap(s->d1,s->dp1,31u,27u)) +
            0.041464390530886956f * (tap(s->d1,s->dp1,31u,16u) + tap(s->d1,s->dp1,31u,26u)) +
            0.06591039391505207f * (tap(s->d1,s->dp1,31u,17u) + tap(s->d1,s->dp1,31u,25u)) +
            0.09309984953947406f * (tap(s->d1,s->dp1,31u,18u) + tap(s->d1,s->dp1,31u,24u)) +
            0.11829177835273737f * (tap(s->d1,s->dp1,31u,19u) + tap(s->d1,s->dp1,31u,23u)) +
            0.13620590247679107f * (tap(s->d1,s->dp1,31u,20u) + tap(s->d1,s->dp1,31u,22u)) +
            0.14270010010002276f * tap(s->d1,s->dp1,31u,21u);
}
static float dec2(const poly_octave *s)
{
        // Half-band filter
        // 16000 Hz sample rate
        // 0-1800 Hz pass band
        return
            -0.00299995f * (tap(s->d2,s->dp2,15u,1u) + tap(s->d2,s->dp2,15u,15u)) +
            0.01858487f * (tap(s->d2,s->dp2,15u,3u) + tap(s->d2,s->dp2,15u,13u)) +
            -0.06984829f * (tap(s->d2,s->dp2,15u,5u) + tap(s->d2,s->dp2,15u,11u)) +
            0.30421664f * (tap(s->d2,s->dp2,15u,7u) + tap(s->d2,s->dp2,15u,9u)) +
            0.5f * tap(s->d2,s->dp2,15u,8u);
}
static float int1a(const poly_octave *s)
{
        return
            -0.0028536199247471473f * (tap(s->i1,s->ip1,31u,7u) + tap(s->i1,s->ip1,31u,31u)) +
            -0.040326725115203695f * (tap(s->i1,s->ip1,31u,8u) + tap(s->i1,s->ip1,31u,30u)) +
            -0.036134596458820015f * (tap(s->i1,s->ip1,31u,9u) + tap(s->i1,s->ip1,31u,29u)) +
            0.033522051189265496f * (tap(s->i1,s->ip1,31u,10u) + tap(s->i1,s->ip1,31u,28u)) +
            -0.031442224275585025f * (tap(s->i1,s->ip1,31u,11u) + tap(s->i1,s->ip1,31u,27u)) +
            0.03258337681750486f * (tap(s->i1,s->ip1,31u,12u) + tap(s->i1,s->ip1,31u,26u)) +
            -0.03538414864961937f * (tap(s->i1,s->ip1,31u,13u) + tap(s->i1,s->ip1,31u,25u)) +
            0.038811868988079715f * (tap(s->i1,s->ip1,31u,14u) + tap(s->i1,s->ip1,31u,24u)) +
            -0.042204493894155204f * (tap(s->i1,s->ip1,31u,15u) + tap(s->i1,s->ip1,31u,23u)) +
            0.045128824129776035f * (tap(s->i1,s->ip1,31u,16u) + tap(s->i1,s->ip1,31u,22u)) +
            -0.04736995557907843f * (tap(s->i1,s->ip1,31u,17u) + tap(s->i1,s->ip1,31u,21u)) +
            0.048831901671617876f * (tap(s->i1,s->ip1,31u,18u) + tap(s->i1,s->ip1,31u,20u)) +
            0.9507771467941135f * tap(s->i1,s->ip1,31u,19u);
}

static float int1b(const poly_octave *s)
{
        return
            -0.015961858776449508f * (tap(s->i1,s->ip1,31u,7u) + tap(s->i1,s->ip1,31u,30u)) +
            -0.056128740058266235f * (tap(s->i1,s->ip1,31u,8u) + tap(s->i1,s->ip1,31u,29u)) +
            0.011026026040094625f * (tap(s->i1,s->ip1,31u,9u) + tap(s->i1,s->ip1,31u,28u)) +
            0.003198795994721635f * (tap(s->i1,s->ip1,31u,10u) + tap(s->i1,s->ip1,31u,27u)) +
            -0.01108582057161854f * (tap(s->i1,s->ip1,31u,11u) + tap(s->i1,s->ip1,31u,26u)) +
            0.01951384497860086f * (tap(s->i1,s->ip1,31u,12u) + tap(s->i1,s->ip1,31u,25u)) +
            -0.030860282826182514f * (tap(s->i1,s->ip1,31u,13u) + tap(s->i1,s->ip1,31u,24u)) +
            0.04707993944078406f * (tap(s->i1,s->ip1,31u,14u) + tap(s->i1,s->ip1,31u,23u)) +
            -0.07155908583004919f * (tap(s->i1,s->ip1,31u,15u) + tap(s->i1,s->ip1,31u,22u)) +
            0.1129220770668398f * (tap(s->i1,s->ip1,31u,16u) + tap(s->i1,s->ip1,31u,21u)) +
            -0.2033122562119347f * (tap(s->i1,s->ip1,31u,17u) + tap(s->i1,s->ip1,31u,20u)) +
            0.6336728217960803f * (tap(s->i1,s->ip1,31u,18u) + tap(s->i1,s->ip1,31u,19u));
}

static float int2a(const poly_octave *s)
{
        return
            0.00036440608905813593f * tap(s->i2,s->ip2,15u,5u) +
            0.0005821260464558225f * tap(s->i2,s->ip2,15u,6u) +
            -0.043244023722481956f * tap(s->i2,s->ip2,15u,7u) +
            -0.10310036386076359f * tap(s->i2,s->ip2,15u,8u) +
            0.13604229993913602f * tap(s->i2,s->ip2,15u,9u) +
            0.5503466630244301f * tap(s->i2,s->ip2,15u,10u) +
            0.4407091552750118f * tap(s->i2,s->ip2,15u,11u) +
            0.009420000864297772f * tap(s->i2,s->ip2,15u,12u) +
            -0.09801301258361905f * tap(s->i2,s->ip2,15u,13u) +
            -0.019627176246818184f * tap(s->i2,s->ip2,15u,14u) +
            0.001762424830497545f * tap(s->i2,s->ip2,15u,15u);
}

static float int2b(const poly_octave *s)
{
        return
            0.001112114188613258f * (tap(s->i2,s->ip2,15u,5u) + tap(s->i2,s->ip2,15u,15u)) +
            -0.005449383064836152f * (tap(s->i2,s->ip2,15u,6u) + tap(s->i2,s->ip2,15u,14u)) +
            -0.07276547446584428f * (tap(s->i2,s->ip2,15u,7u) + tap(s->i2,s->ip2,15u,13u)) +
            -0.0709695783332148f * (tap(s->i2,s->ip2,15u,8u) + tap(s->i2,s->ip2,15u,12u)) +
            0.2904591843823435f * (tap(s->i2,s->ip2,15u,9u) + tap(s->i2,s->ip2,15u,11u)) +
            0.590541634315722f * tap(s->i2,s->ip2,15u,10u);
}

static float int2c(const poly_octave *s)
{
        return
            0.001762424830497545f * tap(s->i2,s->ip2,15u,5u) +
            -0.019627176246818184f * tap(s->i2,s->ip2,15u,6u) +
            -0.09801301258361905f * tap(s->i2,s->ip2,15u,7u) +
            0.009420000864297772f * tap(s->i2,s->ip2,15u,8u) +
            0.4407091552750118f * tap(s->i2,s->ip2,15u,9u) +
            0.5503466630244301f * tap(s->i2,s->ip2,15u,10u) +
            0.13604229993913602f * tap(s->i2,s->ip2,15u,11u) +
            -0.10310036386076359f * tap(s->i2,s->ip2,15u,12u) +
            -0.043244023722481956f * tap(s->i2,s->ip2,15u,13u) +
            0.0005821260464558225f * tap(s->i2,s->ip2,15u,14u) +
            0.00036440608905813593f * tap(s->i2,s->ip2,15u,15u);
}

void poly_octave_reset(poly_octave *s)
{
    unsigned n;
    for(n=0;n<OCTAVE_BANDS;n++){
        octave_band *b=&s->bands[n];
        b->s1r=b->s1i=b->s2r=b->s2i=b->prev_i=0.f;b->sign=1.f;
    }
    memset(s->d1,0,sizeof s->d1);memset(s->d2,0,sizeof s->d2);
    memset(s->i1,0,sizeof s->i1);memset(s->i2,0,sizeof s->i2);
    memset(s->out,0,sizeof s->out);
    s->dp1=s->dp2=s->ip1=s->ip2=s->phase=0u;s->sw.mix=0.f;
}
void poly_octave_init(poly_octave *s)
{
    unsigned n;
    memset(s,0,sizeof *s);
    for(n=0;n<OCTAVE_BANDS;n++) init_band(&s->bands[n],(int)n);
    s->dry=1.f;s->down=.5f;s->up=.5f;
}
int poly_octave_set(poly_octave *s,float dry,float down,float up)
{
    if(!(dry>=0.f && dry<=1.f && down>=0.f && down<=1.f && up>=0.f && up<=1.f)) return 0;
    s->dry=dry;s->down=down;s->up=up;return 1;
}
int poly_octave_enable(poly_octave *s,unsigned enable)
{
    if(enable>1u) return 0;
    if(enable && !fx_switch_active(&s->sw)) poly_octave_reset(s);
    return fx_switch_set(&s->sw,enable);
}
int poly_octave_process(poly_octave *s,float *left,unsigned frames)
{
    unsigned i;
    if(!left || !frames) return -1;
    if(!fx_switch_active(&s->sw)) return 0;
    for(i=0;i<frames;i++){
        float x=left[i],y=s->out[s->phase];
        push(s->d1,&s->dp1,31u,x);
        if(s->phase==2u || s->phase==5u) push(s->d2,&s->dp2,15u,dec1(s));
        if(s->phase==5u){
            unsigned n;float in=dec2(s),up=0.f,down=0.f;
            for(n=0;n<OCTAVE_BANDS;n++) band_tick(&s->bands[n],in,&up,&down);
            push(s->i1,&s->ip1,31u,up*s->up+down*s->down);
            push(s->i2,&s->ip2,15u,int1a(s));
            s->out[0]=int2a(s);s->out[1]=int2b(s);s->out[2]=int2c(s);
            push(s->i2,&s->ip2,15u,int1b(s));
            s->out[3]=int2a(s);s->out[4]=int2b(s);s->out[5]=int2c(s);
            s->phase=0u;
        }else ++s->phase;
        left[i]=fx_mix(x,s->dry*x+y,fx_switch_tick(&s->sw));
        if(!fx_switch_active(&s->sw)) break;
    }
    return 1;
}
