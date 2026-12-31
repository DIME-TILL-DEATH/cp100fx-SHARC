/* Original research prototype inspired by spectral delay feedback models:
 * Parker (2011), doi:10.1155/2011/646134; not a reproduction of that paper. */
#ifndef SPRING_MATH_H
#define SPRING_MATH_H
#include "spring_types.h"
#include <math.h>
#include <string.h>
/* Constant-coefficient transposed DF-II. Keep the original grouping and
 * binary32 literals (including zero/unity products) for strict regression.
 * Expand at each known section, avoiding a dynamic coefficient/section loop. */
#define SPRING_SOS_STEP(X,S,B0,B1,B2,A1,A2) do { \
    float spring_y=(B0)*(X)+(S).z1; \
    (S).z1=(B1)*(X)-(A1)*spring_y+(S).z2; \
    (S).z2=(B2)*(X)-(A2)*spring_y; \
    (X)=spring_y; \
} while(0)

/* scipy.signal.ellip(6,.2,70,4000,fs=24000,output='sos'). */
/* Zero insertion is always +0, and all three numerator coefficients
 * of the first SRC section are positive. Keep the explicit zero add/sub
 * (including signed-zero behavior), and advance every recursive state. */
#define SPRING_SRC_ZERO_FIRST(S,A1,A2) do { \
    float spring_y=0.f+(S).z1; \
    (S).z1=(0.f-(A1)*spring_y)+(S).z2; \
    (S).z2=0.f-(A2)*spring_y; \
    x=spring_y; \
} while(0)
static inline float src24_first(spring_core_sos *s,float x)
{
    SPRING_SOS_STEP(x,s[0],.00694215f,.01178007f,.00694215f,-1.17608742f,.40139607f);
    return x;
}
static inline float src24_zero_first(spring_core_sos *s)
{
    float x;
    SPRING_SRC_ZERO_FIRST(s[0],-1.17608742f,.40139607f);
    return x;
}
static inline float src24_rest(spring_core_sos *s,float x)
{
    SPRING_SOS_STEP(x,s[1],1.f,.56440323f,1.f,-1.0010636f,.62183437f);
    SPRING_SOS_STEP(x,s[2],1.f,.04144234f,1.f,-.89225874f,.87523951f);
    return x;
}
static inline float src24_tick(spring_core_sos *s,float x)
{return src24_rest(s,src24_first(s,x));}
/* Original Butterworth loss at 3 kHz / 2 kHz / 9 kHz. */
static inline float loss_a(spring_core_sos *s,float x)
{
    SPRING_SOS_STEP(x,s[0],.0939808514f,.187961703f,.0939808514f,0.f,.0395661299f);
    SPRING_SOS_STEP(x,s[1],1.f,2.f,1.f,0.f,.446462692f);
    return x;
}
static inline float loss_b(spring_core_sos *s,float x)
{
    SPRING_SOS_STEP(x,s[0],.02607772f,.05215544f,.02607772f,-.55552372f,.11104744f);
    SPRING_SOS_STEP(x,s[1],1.f,2.f,1.f,-.75108142f,.50216284f);
    return x;
}
static inline float loss_upper(spring_core_sos *s,float x)
{
    SPRING_SOS_STEP(x,s[0],.56903559f,1.13807119f,.56903559f,.94280904f,.33333333f);
    return x;
}
static inline float decay_gain(const spring_core_path *p,float fs,float t60)
{
    float dc=(float)p->length+(float)(p->sections*p->stretch)*(1.f-p->a)/(1.f+p->a);
    return fminf(.97f,powf(10.f,-3.f*dc/(fs*t60)));
}
static inline void path_init(spring_core_path *p,unsigned length,unsigned sections,unsigned stretch,float a,float fs,float t60)
{
    p->length=length;p->sections=sections;p->stretch=stretch;p->a=a;
    p->feedback=p->target_feedback=decay_gain(p,fs,t60);
}
/* Each AP section still sees its own K-sample ring. Transpose the old
 * [section][phase] layout to [phase][section], so a whole cascade uses
 * unit-stride memory. Fixed geometry and coefficient remove per-section
 * index multiply and mutable coefficient/loop-bound reads. Only reset
 * creates a path; its geometry is not a runtime control. */
#define SPRING_FIXED_PATH(NAME,LENGTH,SECTIONS,STRETCH,A,LOSS) \
static inline float NAME(spring_core_path *p,float x) \
{ \
    p->feedback+=(p->target_feedback-p->feedback)*(1.f/128.f); \
    unsigned cursor=p->cursor; \
    float old=p->delay[cursor];x+=p->feedback*old; \
    float *ap=p->ap+p->phase*(SECTIONS); \
    for(unsigned i=0;i<(SECTIONS);i++){ \
        float d=ap[i],v=x-(A)*d; \
        x=(A)*v+d;ap[i]=v; \
    } \
    if(++p->phase==(STRETCH))p->phase=0; \
    p->delay[cursor]=LOSS(p->loss,x); \
    if(++cursor==(LENGTH))cursor=0; \
    p->cursor=cursor; \
    return old; \
}
SPRING_FIXED_PATH(path_upper_tick,624u,24u,1u,-.72f,loss_upper)
#undef SPRING_FIXED_PATH
static inline void low_init(spring_low_state *s,float t60)
{
    path_init(&s->low[0],540,48,2,.60f,12000.f,t60);
    path_init(&s->low[1],756,48,3,.55f,12000.f,t60);
}
static inline void low_decay(spring_low_state *s,float t60)
{
    for(unsigned i=0;i<2;i++)s->low[i].target_feedback=decay_gain(&s->low[i],12000.f,t60);
}
/* Two independent dispersive paths at 12 kHz. Interleave the recurrences
 * to expose independent operations and share one fixed-count loop. Each
 * lane retains its own phase, cursor, feedback and arithmetic order.
 * Keep the paired scalar schedule: isolated SIMD was slower in the full effect. */
static inline float low_pair_tick(spring_low_state *s,float x)
{
    spring_core_path *pa=&s->low[0],*pb=&s->low[1];
    pa->feedback+=(pa->target_feedback-pa->feedback)*(1.f/128.f);
    pb->feedback+=(pb->target_feedback-pb->feedback)*(1.f/128.f);
    unsigned ca=pa->cursor,cb=pb->cursor;
    float old_a=pa->delay[ca],old_b=pb->delay[cb];
    float xa=x,xb=x;
    xa+=pa->feedback*old_a;
    xb+=pb->feedback*old_b;
    float *ap_a=pa->ap+pa->phase*48u,*ap_b=pb->ap+pb->phase*48u;
    for(unsigned i=0;i<48u;i++){
        float da=ap_a[i],db=ap_b[i];
        float va=xa-.60f*da,vb=xb-.55f*db;
        xa=.60f*va+da;xb=.55f*vb+db;
        ap_a[i]=va;ap_b[i]=vb;
    }
    if(++pa->phase==2u)pa->phase=0;
    if(++pb->phase==3u)pb->phase=0;
    pa->delay[ca]=loss_a(pa->loss,xa);
    pb->delay[cb]=loss_b(pb->loss,xb);
    if(++ca==540u)ca=0;
    if(++cb==756u)cb=0;
    pa->cursor=ca;pb->cursor=cb;
    return 2.f*(.5f*old_a+.35f*old_b);
}
static inline float low_tick(spring_low_state *s,float x)
{
    float filtered=src24_tick(s->dec,x),v;
    if(!s->parity)v=src24_first(s->interp,low_pair_tick(s,filtered));
    else v=src24_zero_first(s->interp);
    s->parity^=1u;
    return src24_rest(s->interp,v);
}
#endif
