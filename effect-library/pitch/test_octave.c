#include "octave.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 16384u
#define PI 3.14159265358979323846
static poly_octave a,b;
static float x[N],y[N],z[N];
static double power(const float *v,double f)
{
    unsigned i;double r=0.,j=0.;
    for(i=8192;i<N;i++){double p=2.*PI*f*i/48000.;r+=v[i]*cos(p);j+=v[i]*sin(p);}
    return r*r+j*j;
}
static void input(void)
{
    unsigned i;
    for(i=0;i<N;i++) x[i]=(float)(.25*sin(2.*PI*440.*i/48000.));
}
int main(void)
{
    unsigned i;
    input();memcpy(y,x,sizeof x);memcpy(z,x,sizeof x);
    poly_octave_init(&a);poly_octave_init(&b);
    assert(poly_octave_process(&a,y,N)==0 && !memcmp(y,x,sizeof x));
    assert(!poly_octave_set(&a,1.1f,0.f,1.f));
    assert(poly_octave_set(&a,0.f,0.f,1.f) && poly_octave_set(&b,0.f,0.f,1.f));
    assert(poly_octave_enable(&a,1) && poly_octave_enable(&b,1));
    assert(poly_octave_process(&a,y,N)==1);
    for(i=0;i<N;i+=32) assert(poly_octave_process(&b,z+i,32)==1);
    assert(!memcmp(y,z,sizeof y));
    assert(power(y,880.)>10.*power(y,440.));
    assert(power(y,880.)>10.);
    assert(poly_octave_set(&a,0.f,1.f,0.f));
    poly_octave_reset(&a);memcpy(y,x,sizeof x);poly_octave_process(&a,y,N);
    assert(power(y,220.)>10.*power(y,440.) && power(y,220.)>10.);
    for(i=0;i<N;i++) assert(fx_float_isfinite(y[i]) && fabsf(y[i])<4.f);
    poly_octave_enable(&a,0);memcpy(y,x,sizeof x);poly_octave_process(&a,y,N);
    assert(!memcmp(y+128,x+128,(N-128)*sizeof(float)));
    printf("octave smoke test: host state %zu bytes\n",sizeof a);
    return 0;
}
