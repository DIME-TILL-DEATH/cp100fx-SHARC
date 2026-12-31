#ifndef CP100FX_EQ_CASCADE_H
#define CP100FX_EQ_CASCADE_H
#include "../../config.h"
#if CP100FX_EQ_ASM_PROBE
#include "fx.h"
#include "legacy_dsp_utils.h"
#include <stddef.h>
#include <limits.h>
#include <float.h>
/* Native descriptor in DM, all pair starts even-word aligned.
 * 14 words per section: histories 0,1 then a2,a1,b2,b1,b0.
 * For first order histories are x1,y1 and unused a2,b2 are zero.
 * Lane 0=L, lane 1=R; mono uses lane 0 only, not a fake second stream. */
#define CP100FX_EQ_SECTION_WORDS 14u
typedef struct {float raw[7u*CP100FX_EQ_SECTION_WORDS+1u];} cp100fx_eq_cascade_t;
static inline float *cp100fx_eq_even(float *p)
{
    return p+(((uintptr_t)p/sizeof(float))&1u);
}
static inline void cp100fx_eq_pair(float *p,float x){p[0]=x;p[1]=x;}
static inline void cp100fx_eq_pack_df2(float *p,const legacy_biquad *c)
{
    cp100fx_eq_pair(p+4,c->a2);cp100fx_eq_pair(p+6,c->a1);
    cp100fx_eq_pair(p+8,c->b2);cp100fx_eq_pair(p+10,c->b1);
    cp100fx_eq_pair(p+12,c->b0);
}
static inline void cp100fx_eq_pack_first(float *p,const legacy_first_order_coeff *c)
{
    cp100fx_eq_pair(p+4,0.f);cp100fx_eq_pair(p+6,c->a1);
    cp100fx_eq_pair(p+8,0.f);cp100fx_eq_pair(p+10,c->b1);
    cp100fx_eq_pair(p+12,c->b0);
}
static inline void cp100fx_eq_cascade_reset(cp100fx_eq_cascade_t *s,unsigned sections)
{
    float *p=cp100fx_eq_even(s->raw);
    for(unsigned k=0;k<sections;++k,p+=CP100FX_EQ_SECTION_WORDS)
        p[0]=p[1]=p[2]=p[3]=0.f;
}
typedef struct {
    float *data,*sections;
    unsigned frames,stereo,cuts;
    unsigned save[25];
} cp100fx_eq_job_t;
#if defined(CP100FX_DSP_BENCH_HOST) && CP100FX_DSP_BENCH_HOST
/* Only a portable model of the section-major assembly schedule, not an
 * assembler or simulator. Exact arithmetic grouping matches scalar oracle. */
static inline void cp100fx_eq_cascade_run(cp100fx_eq_job_t *j)
{
    unsigned stride=j->stereo?2u:1u,sections=j->cuts?7u:3u;
    for(unsigned k=0;k<sections;++k){
        float *s=j->sections+k*CP100FX_EQ_SECTION_WORDS;
        int first=j->cuts&&(k==0u||k==6u);
        for(unsigned c=0;c<stride;++c){
            float h0=s[c],h1=s[2u+c];
            for(unsigned i=0;i<j->frames;++i){
                float *p=j->data+i*stride+c,x=*p,y;
                if(first){y=(s[12u+c]*x+s[10u+c]*h0)+s[6u+c]*h1;h0=x;h1=y;}
                else{
                    float w=(x+h0*s[4u+c])+h1*s[6u+c];
                    y=(h0*s[8u+c]+h1*s[10u+c])+w*s[12u+c];h0=h1;h1=w;
                }
                *p=y;
            }
            s[c]=h0;s[2u+c]=h1;
        }
    }
}
#else
/* SHARC normal-word C ABI; assembler indexes this job by 32-bit words. */
typedef char cp100fx_eq_job_abi[(CHAR_BIT==32 && sizeof(float)==1 &&
    sizeof(void *)==1 && offsetof(cp100fx_eq_job_t,data)==0 &&
    offsetof(cp100fx_eq_job_t,sections)==1 && offsetof(cp100fx_eq_job_t,frames)==2 &&
    offsetof(cp100fx_eq_job_t,stereo)==3 && offsetof(cp100fx_eq_job_t,cuts)==4 &&
    offsetof(cp100fx_eq_job_t,save)==5 && sizeof(cp100fx_eq_job_t)==30)?1:-1];
extern void cp100fx_eq_cascade_run(cp100fx_eq_job_t *j);
#endif
/* Called on private block scratch only. Advance exactly the frames that
 * the legacy ramp would process, including its final zero-gain frame.
 * One assembly entry covers the entire cascade. */
static inline int cp100fx_eq_cascade_process(cp100fx_eq_cascade_t *s,fx_switch *sw,
    float *left,float *right,unsigned frames,unsigned cuts,int wet_enabled)
{
    float work[2u*CP100FX_AUDIO_BLOCK_FRAMES+1u];
    float *data=cp100fx_eq_even(work);
    unsigned n=frames,stride=right?2u:1u;
    if(!sw->enabled){
        unsigned fade=(unsigned)(sw->mix*FX_FADE_FRAMES);
        if(n>fade)n=fade;
    }
    if(!n)return 0;
    for(unsigned i=0;i<n;++i){
        data[i*stride]=left[i];
        if(right)data[i*stride+1u]=right[i];
    }
    if(cuts||wet_enabled){
        cp100fx_eq_job_t job;
        job.data=data;job.sections=cp100fx_eq_even(s->raw);
        job.frames=n;job.stereo=right!=0;job.cuts=cuts;
        cp100fx_eq_cascade_run(&job);
    }
    if(sw->enabled&&sw->mix==1.f){
        for(unsigned i=0;i<n;++i){
            left[i]=fx_mix(left[i],wet_enabled?data[i*stride]:left[i],1.f);
            if(right)right[i]=fx_mix(right[i],wet_enabled?data[i*stride+1u]:right[i],1.f);
        }
    }else{
        for(unsigned i=0;i<n;++i){
            float g=fx_switch_tick(sw);
            left[i]=fx_mix(left[i],wet_enabled?data[i*stride]:left[i],g);
            if(right)right[i]=fx_mix(right[i],wet_enabled?data[i*stride+1u]:right[i],g);
        }
    }
    return 1;
}
/* Variant 2: fixed stereo stride and a single transactional scratch block.
 * Original planes remain the dry source until all output has been checked.
 * No changes to the measured Pass 5 assembly or descriptor format. */
static inline int cp100fx_eq_cascade_direct_stereo(cp100fx_eq_cascade_t *s,fx_switch *sw,
    float *left,float *right,unsigned frames,unsigned cuts,int wet_enabled)
{
    float work[2u*CP100FX_AUDIO_BLOCK_FRAMES+1u];
    float *data=cp100fx_eq_even(work);
    unsigned n=frames;
    if(!sw->enabled){
        unsigned fade=(unsigned)(sw->mix*FX_FADE_FRAMES);
        if(n>fade)n=fade;
    }
    if(!n)return 0;
    for(unsigned i=0u;i<n;++i){
        data[2u*i]=left[i];data[2u*i+1u]=right[i];
    }
    if(cuts||wet_enabled){
        cp100fx_eq_job_t job;
        job.data=data;job.sections=cp100fx_eq_even(s->raw);
        job.frames=n;job.stereo=1u;job.cuts=cuts;
        cp100fx_eq_cascade_run(&job);
    }
    if(wet_enabled&&sw->enabled&&sw->mix==1.f){
        for(unsigned i=0u;i<n;++i){
            float a=fx_mix(left[i],data[2u*i],1.f);
            float b=fx_mix(right[i],data[2u*i+1u],1.f);
            if(!(a>=-FLT_MAX&&a<=FLT_MAX&&b>=-FLT_MAX&&b<=FLT_MAX))return -1;
            data[2u*i]=a;data[2u*i+1u]=b;
        }
    }else{
        /* Advance the complete ramp before validating, just like variant 1. */
        for(unsigned i=0u;i<n;++i){
            float l=left[i],r=right[i],g=fx_switch_tick(sw);
            data[2u*i]=fx_mix(l,wet_enabled?data[2u*i]:l,g);
            data[2u*i+1u]=fx_mix(r,wet_enabled?data[2u*i+1u]:r,g);
        }
        for(unsigned i=0u;i<n;++i){
            float a=data[2u*i],b=data[2u*i+1u];
            if(!(a>=-FLT_MAX&&a<=FLT_MAX&&b>=-FLT_MAX&&b<=FLT_MAX))return -1;
        }
    }
    /* Legacy fault policy validates the whole requested block, including
     * the unchanged dry suffix after a disable ramp ends. */
    for(unsigned i=n;i<frames;++i){
        float a=left[i],b=right[i];
        if(!(a>=-FLT_MAX&&a<=FLT_MAX&&b>=-FLT_MAX&&b<=FLT_MAX))return -1;
    }
    for(unsigned i=0u;i<n;++i){
        left[i]=data[2u*i];right[i]=data[2u*i+1u];
    }
    return 1;
}
#endif
#endif
