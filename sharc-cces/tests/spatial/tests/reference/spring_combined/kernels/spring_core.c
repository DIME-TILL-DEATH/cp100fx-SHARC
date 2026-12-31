/* Original research prototype inspired by spectral delay feedback models:
 * Parker (2011), doi:10.1155/2011/646134; not a reproduction of that paper. */
#include "spring_core.h"
#include <math.h>
#include <string.h>
typedef struct {float b0,b1,b2,a1,a2;} coeff;
/* scipy.signal.ellip(6,.2,70,4000,fs=24000,output='sos'). */
static const coeff src[3]={
    {.00694215f,.01178007f,.00694215f,-1.17608742f,.40139607f},
    {1.f,.56440323f,1.f,-1.0010636f,.62183437f},
    {1.f,.04144234f,1.f,-.89225874f,.87523951f}
};
/* Butterworth loss: 4th order at 3 kHz or 2 kHz (Fs=12 kHz),
 * upper path 2nd order at 9 kHz (Fs=24 kHz). */
static const coeff loss[3][2]={
    {{.0939808514f,.187961703f,.0939808514f,0.f,.0395661299f},{1.f,2.f,1.f,0.f,.446462692f}},
    {{.02607772f,.05215544f,.02607772f,-.55552372f,.11104744f},{1.f,2.f,1.f,-.75108142f,.50216284f}},
    {{.56903559f,1.13807119f,.56903559f,.94280904f,.33333333f},{1.f,0.f,0.f,0.f,0.f}}
};
static float sos(float x,spring_core_sos *s,const coeff *c,unsigned n)
{
    for(unsigned i=0;i<n;i++){
        float y=c[i].b0*x+s[i].z1;
        s[i].z1=c[i].b1*x-c[i].a1*y+s[i].z2;
        s[i].z2=c[i].b2*x-c[i].a2*y;x=y;
    }
    return x;
}
static float decay_gain(const spring_core_path *p,float fs,float t60)
{
    float dc=(float)p->length+(float)(p->sections*p->stretch)*(1.f-p->a)/(1.f+p->a);
    return fminf(.97f,powf(10.f,-3.f*dc/(fs*t60)));
}
static void path_init(spring_core_path *p,unsigned length,unsigned sections,unsigned stretch,float a,float fs,float t60)
{
    p->length=length;p->sections=sections;p->stretch=stretch;p->a=a;
    p->feedback=p->target_feedback=decay_gain(p,fs,t60);
}
static float path_tick(spring_core_path *p,float x,unsigned type)
{
    p->feedback+=(p->target_feedback-p->feedback)*(1.f/128.f);
    float old=p->delay[p->cursor];x+=p->feedback*old;
    for(unsigned i=0;i<p->sections;i++){
        unsigned j=i*p->stretch+p->phase;
        float d=p->ap[j],v=x-p->a*d;
        x=p->a*v+d;p->ap[j]=v;
    }
    if(++p->phase==p->stretch)p->phase=0;
    p->delay[p->cursor]=sos(x,p->loss,loss[type],type==2?1u:2u);
    if(++p->cursor==p->length)p->cursor=0;
    return old;
}
int spring_core_init(spring_core *s,unsigned mode,const float *ir,unsigned n,float t60,float early_gain,float tail_gain)
{
    if(!s||mode>SPRING_CORE_HYBRID||!(t60>=.15f&&t60<=4.f)||
       !(early_gain>=0.f&&early_gain<=1.f)||!(tail_gain>=0.f&&tail_gain<=1.f))return 0;
    if(mode==SPRING_CORE_HYBRID){
        if(!ir||!n||n>SPRING_CORE_IR_MAX)return 0;
        for(unsigned i=0;i<n;i++)if(!isfinite(ir[i]))return 0;
    }else if(ir||n)return 0;
    memset(s,0,sizeof *s);s->mode=mode;s->ir=ir;s->n=n;s->early_gain=early_gain;s->tail_gain=tail_gain;
    path_init(&s->low[0],540,48,2,.60f,12000.f,t60);
    path_init(&s->low[1],756,48,3,.55f,12000.f,t60);
    if(mode==SPRING_CORE_PARAMETRIC)path_init(&s->extra.upper,624,24,1,-.72f,24000.f,t60);
    return 1;
}
int spring_core_set_decay(spring_core *s,float t60)
{
    if(!s||!(t60>=.15f&&t60<=4.f))return 0;
    for(unsigned i=0;i<2;i++)s->low[i].target_feedback=decay_gain(&s->low[i],12000.f,t60);
    if(s->mode==SPRING_CORE_PARAMETRIC)s->extra.upper.target_feedback=decay_gain(&s->extra.upper,24000.f,t60);
    return 1;
}
float spring_core_tick(spring_core *s,float x)
{
    float filtered=sos(x,s->dec,src,3),v=0.f;
    if(!s->parity){
        float a=path_tick(&s->low[0],filtered,0),b=path_tick(&s->low[1],filtered,1);
        v=2.f*(.5f*a+.35f*b);
    }
    s->parity^=1u;
    float tail=sos(v,s->interp,src,3),early=0.f;
    if(s->mode==SPRING_CORE_PARAMETRIC){early=.08f*path_tick(&s->extra.upper,x,2);}
    else{
        float *h=s->extra.history;unsigned i=0,j=s->cursor+1u;
        h[s->cursor]=x;
        while(j)early+=s->ir[i++]*h[--j];
        j=s->n;
        while(i<s->n)early+=s->ir[i++]*h[--j];
        if(++s->cursor==s->n)s->cursor=0;
    }
    return s->tail_gain*tail+s->early_gain*early;
}
