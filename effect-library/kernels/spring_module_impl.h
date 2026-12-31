/* Private compile-time specialization; include from exactly one module TU. */
#include "spring_math.h"
#include <string.h>
/* 48k -> 24k anti-alias and zero-insertion reconstruction. Elliptic order
 * 8, 0.1 dB ripple <=9.5 kHz, >=75 dB stopband from 12 kHz (design). */
static inline float src_first(spring_core_sos *s,float x)
{
    SPRING_SOS_STEP(x,s[0],0.006011560543f,0.0106585395f,0.006011560543f,-1.062271881f,0.3334587475f);
    return x;
}
static inline float src_zero_first(spring_core_sos *s)
{
    float x;
    SPRING_SRC_ZERO_FIRST(s[0],-1.062271881f,0.3334587475f);
    return x;
}
static inline float src_rest(spring_core_sos *s,float x)
{
    SPRING_SOS_STEP(x,s[1],1.f,0.7857101909f,1.f,-0.8643113701f,0.5381227804f);
    SPRING_SOS_STEP(x,s[2],1.f,0.1718540992f,1.f,-0.6685133509f,0.7619824098f);
    SPRING_SOS_STEP(x,s[3],1.f,-0.06001796693f,1.f,-0.5803649432f,0.9281654737f);
    return x;
}
static inline float src_tick(spring_core_sos *s,float x)
{return src_rest(s,src_first(s,x));}
#undef SPRING_SRC_ZERO_FIRST
#undef SPRING_SOS_STEP
static float unit(unsigned x){return (float)x/127.f;}
static float decay(unsigned x){float u=unit(x);return .15f+3.85f*u*u;}
static fx_spring_controls controls(const unsigned *r)
{
    float f=1500.f+9500.f*unit(r[FX_SPRING_TONE]);
    fx_spring_controls c={unit(r[FX_SPRING_MIX]),(float)r[FX_SPRING_DWELL]/64.f,
        1.f-expf(-6.28318530718f*f/FX_SAMPLE_RATE),unit(r[FX_SPRING_DRIP]),unit(r[FX_SPRING_TAIL_LEVEL])};
    return c;
}
void SPRING_FN(_reset)(SPRING_INSTANCE *s)
{
    unsigned enable=s->tail.enabled,tails=s->tail.tails;
    s->target=s->live=controls(s->raw);
    float t60=decay(s->raw[FX_SPRING_DECAY]);
    memset(&s->low,0,sizeof s->low);low_init(&s->low,t60);
#if SPRING_HYBRID
    memset(s->history,0,sizeof s->history);s->cursor=0;
#else
    memset(&s->upper,0,sizeof s->upper);path_init(&s->upper,624,24,1,-.72f,24000.f,t60);
#endif
    memset(s->dec,0,sizeof s->dec);memset(s->interp,0,sizeof s->interp);
    s->parity=s->released=0;s->tone_state=0.f;
    fx_tail_init(&s->tail);s->tail.enabled=enable;s->tail.tails=tails;
}
void SPRING_FN(_init)(SPRING_INSTANCE *s)
{
    const unsigned defaults[FX_SPRING_PARAMS]={32,SPRING_HYBRID?1u:0u,75,64,100,127,127};
    memset(s,0,sizeof *s);memcpy(s->raw,defaults,sizeof defaults);s->tail.tails=1;
    SPRING_FN(_reset)(s);
}
int SPRING_FN(_active)(const SPRING_INSTANCE *s){return fx_tail_active(&s->tail);}
#if SPRING_HYBRID
int SPRING_FN(_bind_ir)(SPRING_INSTANCE *s,unsigned type,const float *ir,unsigned n)
{
    if(SPRING_FN(_active)(s)||type>=FX_SPRING_TYPE_COUNT||n>SPRING_CORE_IR_MAX||(!ir!=!n))return 0;
    for(unsigned i=0;i<n;i++)if(!fx_float_isfinite(ir[i]))return 0;
    s->ir_profiles[type]=(fx_spring_ir){ir,n};
    if(type==s->raw[FX_SPRING_TYPE])SPRING_FN(_reset)(s);
    return 1;
}
#endif
int SPRING_FN(_set)(SPRING_INSTANCE *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE){
        if(v>1)return 0;
#if SPRING_HYBRID
        if(v&&!s->ir_profiles[s->raw[FX_SPRING_TYPE]].taps)return 0;
#endif
        if(v&&!SPRING_FN(_active)(s))SPRING_FN(_reset)(s);
        if(v)s->released=0;
        return fx_tail_set(&s->tail,p,v);
    }
    if(p==FX_TAILS)return fx_tail_set(&s->tail,p,v);
    if(p==FX_TYPE)p=FX_SPRING_TYPE;
    if(p>=FX_SPRING_PARAMS||v>127)return 0;
    if(p==FX_SPRING_TYPE){
#if SPRING_HYBRID
        if(v>=FX_SPRING_TYPE_COUNT||!s->ir_profiles[v].taps)return 0;
        if(v==s->raw[p])return 1;
        if(SPRING_FN(_active)(s))return 0;
        s->raw[p]=v;SPRING_FN(_reset)(s);return 1;
#else
        return 0;
#endif
    }
    if(s->raw[p]==v)return 1;
    s->raw[p]=v;s->target=controls(s->raw);
    if(p==FX_SPRING_DECAY){
        float t60=decay(v);low_decay(&s->low,t60);
#if !SPRING_HYBRID
        s->upper.target_feedback=decay_gain(&s->upper,24000.f,t60);
#endif
    }
    if(!SPRING_FN(_active)(s))SPRING_FN(_reset)(s);
    return 1;
}
/* One audio kernel for all lifecycle paths. Preserve expression grouping,
 * coefficients and the input multiplication even when send is 0 or 1. */
static inline void wet_tick(SPRING_INSTANCE *s,float send)
{
    const fx_spring_controls *a=&s->live;
    float filtered=src_tick(s->dec,send*a->dwell),y;
    if(!s->parity){
        float tail=low_tick(&s->low,filtered),early=0.f;
#if SPRING_HYBRID
        const fx_spring_ir *ir=&s->ir_profiles[s->raw[FX_SPRING_TYPE]];
        unsigned i=0,j=s->cursor+1u;
        s->history[s->cursor]=filtered;
        while(j)early+=ir->coeff[i++]*s->history[--j];
        j=ir->taps;
        while(i<ir->taps)early+=ir->coeff[i++]*s->history[--j];
        if(++s->cursor==ir->taps)s->cursor=0;
#else
        early=.08f*path_upper_tick(&s->upper,filtered);
#endif
        y=src_first(s->interp,2.f*(a->tail*tail+a->drip*early));
    }else y=src_zero_first(s->interp);
    s->parity^=1u;
    y=src_rest(s->interp,y);s->tone_state+=a->tone*(y-s->tone_state);
}

/* The internal gains/targets are finite and in [0,1] by construction.
 * Explicit clamp avoids library min/max calls in the transition path. */
static inline float spring_gain_step(float x,float target)
{
    const float d=1.f/FX_FADE_FRAMES;
    if(x<target){float next=x+d;return next<target?next:target;}
    if(x>target){float next=x-d;return next>target?next:target;}
    return target;
}
static inline void quiet_tick(SPRING_INSTANCE *s)
{
    /* Both wet channels are the same tone_state. One comparison suffices. */
    if(fabsf(s->tone_state)<.0000316227766f){
        if(++s->tail.quiet>=FX_SAMPLE_RATE/2u)s->tail.forced=1;
    }else s->tail.quiet=0;
}
static inline float tick(SPRING_INSTANCE *s,float x)
{
    fx_spring_controls *a=&s->live,*t=&s->target;
    a->mix=fx_approach(a->mix,t->mix);a->dwell=fx_approach(a->dwell,t->dwell);
    a->tone=fx_approach(a->tone,t->tone);a->drip=fx_approach(a->drip,t->drip);a->tail=fx_approach(a->tail,t->tail);
    fx_tail *q=&s->tail;
    q->send=spring_gain_step(q->send,q->enabled?1.f:0.f);
    q->wet=spring_gain_step(q->wet,q->enabled||(!q->forced&&q->excited)?1.f:0.f);
    q->dry=spring_gain_step(q->dry,q->enabled?1.f-a->mix:1.f);
    float send=x*q->send;
    wet_tick(s,send);
    if(send!=0.f)q->excited=1;
    if(!q->enabled&&!q->send){
        if(!q->forced)quiet_tick(s);
        if(s->released<12u*FX_SAMPLE_RATE){
            if(++s->released==12u*FX_SAMPLE_RATE)q->forced=1;
        }
    }
    return s->tone_state*a->mix*q->wet;
}

enum {SPRING_BLOCK_DYNAMIC,SPRING_BLOCK_ENABLED,SPRING_BLOCK_RELEASE,SPRING_BLOCK_FADE};
static inline int settled(float x,float target)
{
    /* A rounded fixed point is stable even if the target differs by a few
     * ULPs. Do not snap to target or approximate the smoothing curve. */
    union {float value;uint32_t bits;} before,after;
    before.value=x;after.value=fx_approach(x,target);
    return before.bits==after.bits;
}
static inline unsigned block_kind(const SPRING_INSTANCE *s)
{
    const fx_tail *q=&s->tail;
    const fx_spring_controls *a=&s->live,*t=&s->target;
    if(!q->excited)return SPRING_BLOCK_DYNAMIC;
    unsigned mode=SPRING_BLOCK_FADE;
    if(q->enabled){
        float dry=1.f-a->mix;
        if(q->send==1.f&&q->wet==1.f&&q->dry==dry)mode=SPRING_BLOCK_ENABLED;
    }else if(!q->forced&&q->send==0.f&&q->wet==1.f&&q->dry==1.f&&s->released<12u*FX_SAMPLE_RATE){
        mode=SPRING_BLOCK_RELEASE;
    }
    if(!settled(a->mix,t->mix)||!settled(a->dwell,t->dwell)||
       !settled(a->tone,t->tone)||!settled(a->drip,t->drip)||
       !settled(a->tail,t->tail))return SPRING_BLOCK_DYNAMIC;
    return mode;
}
static inline float enabled_tick(SPRING_INSTANCE *s,float x)
{
    wet_tick(s,x*1.f);
    return s->tone_state*s->live.mix*1.f;
}
static inline float release_tick(SPRING_INSTANCE *s,float x)
{
    wet_tick(s,x*0.f);
    quiet_tick(s);
    if(++s->released==12u*FX_SAMPLE_RATE)s->tail.forced=1;
    /* Forced retirement changes wet gain on the NEXT sample, as before. */
    return s->tone_state*s->live.mix*1.f;
}
/* A settled control is still settled during a gain ramp. The direction
 * of send and (when disabled) dry is known; excited stays set. Do not
 * change the wet gain until the sample AFTER forced becomes set. */
static inline float gain_up(float x)
{
    float next=x+1.f/FX_FADE_FRAMES;
    return next<1.f?next:1.f;
}
static inline float gain_down(float x)
{
    float next=x-1.f/FX_FADE_FRAMES;
    return next>0.f?next:0.f;
}
static inline float settled_fade_tick(SPRING_INSTANCE *s,float x)
{
    fx_tail *q=&s->tail;
    if(q->enabled){
        q->send=gain_up(q->send);
        q->wet=gain_up(q->wet);
        q->dry=spring_gain_step(q->dry,1.f-s->live.mix);
    }else{
        q->send=gain_down(q->send);
        q->wet=q->forced?gain_down(q->wet):gain_up(q->wet);
        q->dry=gain_up(q->dry);
    }
    wet_tick(s,x*q->send);
    if(!q->enabled&&!q->send){
        if(!q->forced)quiet_tick(s);
        if(s->released<12u*FX_SAMPLE_RATE){
            if(++s->released==12u*FX_SAMPLE_RATE)q->forced=1;
        }
    }
    return s->tone_state*s->live.mix*q->wet;
}
/* Initial send fade: wet remains one until send first reaches zero.
 * Do not test activity, quiet or the deadline on every positive-send sample.
 * The exact grid bound includes the zero-send sample. Caller has proved
 * settled controls and excited state; all other cases keep generic fade. */
static inline unsigned initial_fade_frames(const SPRING_INSTANCE *s,unsigned frames)
{
    const fx_tail *q=&s->tail;
    if(q->enabled||q->forced||q->wet!=1.f||s->released>=12u*FX_SAMPLE_RATE||
       !(q->send>0.f&&q->send<=1.f))return 0;
    float count=q->send*(float)FX_FADE_FRAMES;
    unsigned n=(unsigned)count;
    if((float)n!=count)return 0;
    return n<frames?n:frames;
}
static inline float initial_fade_tick(SPRING_INSTANCE *s,float x)
{
    s->tail.send-=1.f/FX_FADE_FRAMES;
    s->tail.dry=gain_up(s->tail.dry);
    wet_tick(s,x*s->tail.send);
    return s->tone_state*s->live.mix*1.f;
}
static inline void initial_fade_finish(SPRING_INSTANCE *s)
{
    /* The zero-send sample itself is the first quiet/released sample.
     * Its wet stays one even when this observation forces retirement. */
    if(s->tail.send==0.f){
        quiet_tick(s);
        if(++s->released==12u*FX_SAMPLE_RATE)s->tail.forced=1;
    }
}
/* Final fade has no send, no quiet decision and no control motion.
 * Wet advances on a binary-exact 1/128 grid. Check the grid before
 * converting to a loop count; a non-grid value uses the generic fade.
 * This includes the sample that reaches zero, then leaves idle dry
 * samples untouched. Caller has already proved controls are settled. */
static inline unsigned final_fade_frames(const SPRING_INSTANCE *s,unsigned frames)
{
    const fx_tail *q=&s->tail;
    if(q->enabled||!q->forced||q->send!=0.f||q->dry!=1.f||
       !(q->wet>0.f&&q->wet<=1.f))return 0;
    float count=q->wet*(float)FX_FADE_FRAMES;
    unsigned n=(unsigned)count;
    if((float)n!=count)return 0;
    return n<frames?n:frames;
}
static inline float final_fade_tick(SPRING_INSTANCE *s,float x)
{
    s->tail.wet-=1.f/FX_FADE_FRAMES;
    wet_tick(s,x*0.f);
    return s->tone_state*s->live.mix*s->tail.wet;
}
static inline void final_fade_finish(SPRING_INSTANCE *s,unsigned n)
{
    /* Already forced: the counter is not used by the wet kernel or mix.
     * Saturate once, exactly as n per-sample updates would do. */
    const unsigned limit=12u*FX_SAMPLE_RATE;
    if(s->released<limit){
        unsigned room=limit-s->released;
        s->released+=n<room?n:room;
    }
}
int SPRING_FN(_process)(SPRING_INSTANCE *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!SPRING_FN(_active)(s))return 0;
    unsigned i=0,mode=block_kind(s);
    if(mode==SPRING_BLOCK_ENABLED){
        for(;i<b.frames;i++){
            float l=b.left[i],r=b.right[i],wet=enabled_tick(s,l);
            b.left[i]=l*s->tail.dry+wet;b.right[i]=r*s->tail.dry+wet;
        }
        return 1;
    }
    if(mode==SPRING_BLOCK_FADE){
        unsigned n=initial_fade_frames(s,b.frames);
        if(n){
            for(;i<n;i++){
                float l=b.left[i],r=b.right[i],wet=initial_fade_tick(s,l);
                b.left[i]=l*s->tail.dry+wet;b.right[i]=r*s->tail.dry+wet;
            }
            initial_fade_finish(s);
            if(i==b.frames)return 1;
            if(!s->tail.forced&&s->tail.dry==1.f)mode=SPRING_BLOCK_RELEASE;
        }
    }
    if(mode==SPRING_BLOCK_RELEASE){
        for(;i<b.frames&&!s->tail.forced;i++){
            float l=b.left[i],r=b.right[i],wet=release_tick(s,l);
            b.left[i]=l*s->tail.dry+wet;b.right[i]=r*s->tail.dry+wet;
        }
        if(i==b.frames)return 1;
    }
    if(mode==SPRING_BLOCK_RELEASE||mode==SPRING_BLOCK_FADE){
        unsigned n=final_fade_frames(s,b.frames-i);
        if(n){
            unsigned end=i+n;
            for(;i<end;i++){
                float l=b.left[i],r=b.right[i],wet=final_fade_tick(s,l);
                b.left[i]=l*s->tail.dry+wet;b.right[i]=r*s->tail.dry+wet;
            }
            final_fade_finish(s,n);
            return 1;
        }
        for(;i<b.frames&&SPRING_FN(_active)(s);i++){
            float l=b.left[i],r=b.right[i],wet=settled_fade_tick(s,l);
            b.left[i]=l*s->tail.dry+wet;b.right[i]=r*s->tail.dry+wet;
        }
        return 1;
    }
    for(;i<b.frames&&SPRING_FN(_active)(s);i++){
        float l=b.left[i],r=b.right[i],wet=tick(s,l);
        b.left[i]=l*s->tail.dry+wet;b.right[i]=r*s->tail.dry+wet;
    }
    return 1;
}
int SPRING_FN(_process_mono)(SPRING_INSTANCE *s,float *l,unsigned frames)
{
    if(!l||!frames)return -1;
    if(!SPRING_FN(_active)(s))return 0;
    unsigned i=0,mode=block_kind(s);
    if(mode==SPRING_BLOCK_ENABLED){
        for(;i<frames;i++){
            float x=l[i],wet=enabled_tick(s,x);l[i]=x*s->tail.dry+wet;
        }
        return 1;
    }
    if(mode==SPRING_BLOCK_FADE){
        unsigned n=initial_fade_frames(s,frames);
        if(n){
            for(;i<n;i++){
                float x=l[i],wet=initial_fade_tick(s,x);l[i]=x*s->tail.dry+wet;
            }
            initial_fade_finish(s);
            if(i==frames)return 1;
            if(!s->tail.forced&&s->tail.dry==1.f)mode=SPRING_BLOCK_RELEASE;
        }
    }
    if(mode==SPRING_BLOCK_RELEASE){
        for(;i<frames&&!s->tail.forced;i++){
            float x=l[i],wet=release_tick(s,x);l[i]=x*s->tail.dry+wet;
        }
        if(i==frames)return 1;
    }
    if(mode==SPRING_BLOCK_RELEASE||mode==SPRING_BLOCK_FADE){
        unsigned n=final_fade_frames(s,frames-i);
        if(n){
            unsigned end=i+n;
            for(;i<end;i++){
                float x=l[i],wet=final_fade_tick(s,x);l[i]=x*s->tail.dry+wet;
            }
            final_fade_finish(s,n);
            return 1;
        }
        for(;i<frames&&SPRING_FN(_active)(s);i++){
            float x=l[i],wet=settled_fade_tick(s,x);l[i]=x*s->tail.dry+wet;
        }
        return 1;
    }
    for(;i<frames&&SPRING_FN(_active)(s);i++){
        float x=l[i],wet=tick(s,x);l[i]=x*s->tail.dry+wet;
    }
    return 1;
}
