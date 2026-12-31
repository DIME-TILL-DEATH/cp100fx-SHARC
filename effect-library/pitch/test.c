#include "classic.h"
#include "adt.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 8192u
#define PI 3.14159265358979323846
static float x[N],a[N],b[N],r[N],t[N];
static classic_pitch p,q;
static pitch_adt d,e;
static void source(void)
{
    unsigned i;
    for(i=0;i<N;i++) x[i]=(float)(.6*sin(2*PI*1000*i/48000.));
}
static double power(const float *z,double f)
{
    unsigned i;
    double re=0.,im=0.;
    for(i=2048;i<N;i++){double ph=2*PI*f*i/48000.;re+=z[i]*cos(ph);im+=z[i]*sin(ph);}
    return re*re+im*im;
}
static void check(const float *z)
{
    unsigned i;
    for(i=0;i<N;i++) assert(fx_float_isfinite(z[i]) && fabsf(z[i])<=.601f);
}
int main(void)
{
    unsigned i;
    source(); memcpy(a,x,sizeof x); memcpy(b,x,sizeof x);
    classic_pitch_init(&p); classic_pitch_init(&q);
    assert(classic_pitch_process(&p,a,N)==0 && !memcmp(a,x,sizeof x));
    assert(!classic_pitch_set(&p,2401.f,1.f));
    assert(classic_pitch_set(&p,1200.f,1.f) && classic_pitch_set(&q,1200.f,1.f));
    assert(classic_pitch_enable(&p,1) && classic_pitch_enable(&q,1));
    assert(classic_pitch_process(&p,a,N)==1);
    for(i=0;i<N;i+=32) assert(classic_pitch_process(&q,b+i,32)==1);
    assert(!memcmp(a,b,sizeof a)); check(a);
    assert(power(a,2000.)>100.*power(a,1000.));
    assert(classic_pitch_mode(&p,PITCH_SLOW));
    assert(!classic_pitch_mode(&p,3u));
    for(i=0;i<N;i+=32){
        assert(classic_pitch_expression(&p,-2400.f,2400.f,(float)i/N));
        assert(classic_pitch_process(&p,a+i,32)==1);
    }
    check(a);
    classic_pitch_set(&p,0.f,1.f);
    classic_pitch_reset(&p); memcpy(a,x,sizeof x);
    classic_pitch_process(&p,a,N); assert(!memcmp(a,x,sizeof a));
    pitch_adt_init(&d,42); pitch_adt_init(&e,42);
    memcpy(a,x,sizeof x); memcpy(b,x,sizeof x);
    assert(pitch_adt_process(&d,a,r,N)==0 && !memcmp(r,x,sizeof x));
    assert(pitch_adt_enable(&d,1) && pitch_adt_enable(&e,1));
    assert(pitch_adt_process(&d,a,r,N)==1);
    for(i=0;i<N;i+=32) assert(pitch_adt_process(&e,b+i,t+i,32)==1);
    assert(!memcmp(a,x,sizeof a) && !memcmp(r,t,sizeof r));
    assert(memcmp(r,x,sizeof r)); check(r);
    assert(!memcmp(r,x,1369u*sizeof(float)));
    assert(d.delay>=456.f && d.delay<=1368.f);
    assert(pitch_adt_enable(&d,0));
    pitch_adt_process(&d,a,r,N);
    assert(!memcmp(r+128,x+128,(N-128)*sizeof(float)));
    puts("classic/ADT smoke tests passed");
    return 0;
}
