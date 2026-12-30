#ifndef FX_LIBRARY_TAIL_H
#define FX_LIBRARY_TAIL_H
#include "../common/fx.h"
/* Pure helpers operating only on the owning module's fields. No shared state
 * or routing. The caller can query active and skip an idle module. */
typedef struct {
    unsigned enabled,tails,excited,quiet,forced;
    float send,wet,dry;
} fx_tail;
static inline void fx_tail_init(fx_tail *s)
{*s=(fx_tail){0,1,0,0,0,0,0,1};}
static inline int fx_tail_set(fx_tail *s,unsigned p,unsigned v)
{
    if(v>1)return 0;
    if(p==FX_TAILS){s->tails=v;if(!v&&!s->enabled)s->forced=1;return 1;}
    if(p!=FX_ENABLE)return 0;
    if(v!=s->enabled){s->enabled=v;s->quiet=0;s->forced=!v&&(!s->tails||!s->excited);}
    return 1;
}
static inline int fx_tail_active(const fx_tail *s)
{return s->enabled||s->send>0.f||s->wet>0.f;}
static inline float fx_tail_step(float x,float target)
{
    float d=1.f/FX_FADE_FRAMES;
    return x<target?fminf(target,x+d):fmaxf(target,x-d);
}
static inline void fx_tail_tick(fx_tail *s,float dry)
{
    s->send=fx_tail_step(s->send,s->enabled?1.f:0.f);
    s->wet=fx_tail_step(s->wet,s->enabled||(!s->forced&&s->excited)?1.f:0.f);
    s->dry=fx_tail_step(s->dry,s->enabled?dry:1.f);
}
static inline void fx_tail_observe(fx_tail *s,float input,float l,float r,unsigned quiet_frames)
{
    if(input!=0.f)s->excited=1;
    if(!s->enabled&&!s->send&&!s->forced){
        if(fabsf(l)<.0000316227766f&&fabsf(r)<.0000316227766f){if(++s->quiet>=quiet_frames)s->forced=1;}
        else s->quiet=0;
    }
}
#endif
