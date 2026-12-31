#include "poly.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define N 16384u
#define PI 3.14159265358979323846
static poly_pitch a,b;
static float x[N],y[N],z[N];
static double power(const float *v,double f)
{
    unsigned i;double r=0.,j=0.;
    for(i=8192;i<N;i++){double p=2.*PI*f*i/48000.;r+=v[i]*cos(p);j+=v[i]*sin(p);}
    return r*r+j*j;
}
int main(void)
{
    unsigned i,mode;
    for(i=0u;i<N;i++)x[i]=(float)(.15*sin(2.*PI*440.*i/48000.)+.15*sin(2.*PI*660.*i/48000.));
    for(mode=0u;mode<3u;mode++){
        unsigned latency=256u<<mode;
        assert(poly_pitch_init(&a,mode));
        memcpy(y,x,sizeof x);poly_pitch_process(&a,y,N);
        assert(poly_pitch_latency(&a)==latency);
        for(i=latency;i<N;i++)assert(y[i]==x[i-latency]);
        assert(poly_pitch_init(&a,mode)&&poly_pitch_init(&b,mode));
        assert(poly_pitch_set(&a,1200.f,1.f)&&poly_pitch_set(&b,1200.f,1.f));
        memcpy(y,x,sizeof x);memcpy(z,x,sizeof x);
        poly_pitch_process(&a,y,N);
        for(i=0u;i<N;i+=32u)poly_pitch_process(&b,z+i,32u);
        assert(!memcmp(y,z,sizeof y));
        for(i=0u;i<N;i++)assert(fx_float_isfinite(y[i])&&fabsf(y[i])<4.f);
        printf("poly %u: 880/440 %.2f; 1320/660 %.2f\n",latency,
            power(y,880.)/(1.+power(y,440.)),power(y,1320.)/(1.+power(y,660.)));
        if(mode==2u){
            assert(power(y,880.)>10. && power(y,1320.)>10.);
            assert(power(y,880.)>power(y,440.) && power(y,1320.)>power(y,660.));
        }
    }
    return 0;
}
