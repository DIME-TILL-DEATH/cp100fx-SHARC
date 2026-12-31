#include "poly.h"
#include <string.h>
#define PI 3.14159265358979323846f
#define TAU (2.f*PI)
static float wrap(float x){return x-TAU*floorf((x+PI)/TAU);}
static void fft(poly_pitch *s,int inverse)
{
    unsigned i,j,k,m,n=s->n;
    for(i=1u,j=0u;i<n;i++){
        unsigned bit=n>>1;
        for(;j&bit;bit>>=1)j^=bit;
        j^=bit;
        if(i<j){
            float a=s->re[i],b=s->im[i];
            s->re[i]=s->re[j];s->im[i]=s->im[j];
            s->re[j]=a;s->im[j]=b;
        }
    }
    for(m=2u;m<=n;m<<=1){
        unsigned half=m>>1,step=n/m;
        for(i=0u;i<n;i+=m)for(k=0u;k<half;k++){
            unsigned a=i+k,b=a+half,w=k*step;
            float wr=s->wr[w],wi=inverse?-s->wi[w]:s->wi[w];
            float r=s->re[b]*wr-s->im[b]*wi,t=s->re[b]*wi+s->im[b]*wr;
            s->re[b]=s->re[a]-r;s->im[b]=s->im[a]-t;
            s->re[a]+=r;s->im[a]+=t;
        }
    }
}
int poly_pitch_init(poly_pitch *s,unsigned mode)
{
    unsigned k;
    if(mode>2u)return 0;
    memset(s,0,sizeof *s);
    s->n=256u<<mode;s->hop=s->n/4u;
    s->target=s->ratio=s->wet=s->wet_current=1.f;
    for(k=0u;k<s->n;k++)s->window[k]=.5f-.5f*cosf(TAU*(float)k/(float)s->n);
    for(k=0u;k<s->n/2u;k++){
        float p=TAU*(float)k/(float)s->n;
        s->wr[k]=cosf(p);s->wi[k]=-sinf(p);
    }
    return 1;
}
void poly_pitch_reset(poly_pitch *s)
{
    unsigned mode=s->n==256u?0u:s->n==512u?1u:2u;
    float target=s->target,wet=s->wet;
    poly_pitch_init(s,mode);s->target=s->ratio=target;s->wet=s->wet_current=wet;
}
int poly_pitch_set(poly_pitch *s,float cents,float wet)
{
    if(!(cents>=-2400.f && cents<=2400.f && wet>=0.f && wet<=1.f))return 0;
    s->target=powf(2.f,cents/1200.f);s->wet=wet;return 1;
}
unsigned poly_pitch_latency(const poly_pitch *s){return s->n;}
static void frame(poly_pitch *s)
{
    unsigned k,n=s->n,h=n/2u;
    float hop_phase=TAU*(float)s->hop/(float)n;
    float scale=2.f/(3.f*(float)n);
    for(k=0u;k<n;k++){
        s->re[k]=s->input[(s->pos+k)&(n-1u)]*s->window[k];
        s->im[k]=0.f;
    }
    fft(s,0);
    memset(s->mag,0,(h+1u)*sizeof(float));
    memset(s->dominant,0,(h+1u)*sizeof(float));
    /* Basic phase vocoder, direct bin remapping and instantaneous frequency.
     * Intentionally a reference: no phase locking or transient handling yet. */
    for(k=1u;k<h;k++){
        float a=s->re[k],b=s->im[k],mag=sqrtf(a*a+b*b),ph=atan2f(b,a);
        float f=(float)k;
        unsigned to=(unsigned)((float)k*s->ratio+.5f);
        if(s->primed)f+=wrap(ph-s->prev[k]-hop_phase*(float)k)/hop_phase;
        s->prev[k]=ph;
        if(to==0u || to>=h || f*s->ratio>=h || f<0.f)continue;
        s->mag[to]+=mag;
        if(mag>s->dominant[to]){
            s->dominant[to]=mag;s->freq[to]=f*s->ratio;s->seed[to]=ph;
        }
    }
    memset(s->re,0,n*sizeof(float));memset(s->im,0,n*sizeof(float));
    for(k=1u;k<h;k++){
        if(s->mag[k]<1.e-12f){s->live[k]=0u;continue;}
        if(!s->live[k])s->sphase[k]=s->seed[k];
        else s->sphase[k]=wrap(s->sphase[k]+hop_phase*s->freq[k]);
        s->live[k]=1u;
        s->re[k]=s->mag[k]*cosf(s->sphase[k]);s->im[k]=s->mag[k]*sinf(s->sphase[k]);
        s->re[n-k]=s->re[k];s->im[n-k]=-s->im[k];
    }
    fft(s,1);
    for(k=0u;k<n;k++)
        s->ola[(s->clock+k)&(2u*POLY_MAX_N-1u)]+=s->re[k]*s->window[k]*scale;
    s->primed=1u;
}
int poly_pitch_process(poly_pitch *s,float *left,unsigned frames)
{
    unsigned i;
    if(!left || !frames || !s->n)return -1;
    for(i=0u;i<frames;i++){
        float x=left[i],dry=s->input[s->pos],y=s->ola[s->clock],g;
        s->input[s->pos]=x;s->ola[s->clock]=0.f;
        s->pos=(s->pos+1u)&(s->n-1u);
        s->clock=(s->clock+1u)&(2u*POLY_MAX_N-1u);
        s->ratio=fx_approach(s->ratio,s->target);
        s->wet_current=fx_approach(s->wet_current,s->wet);
        if(++s->ticks==s->hop){s->ticks=0u;frame(s);}
        g=fabsf(s->ratio-1.f)*200.f;
        if(g>1.f)g=1.f;
        left[i]=fx_mix(dry,y,g*s->wet_current);
    }
    return 1;
}
