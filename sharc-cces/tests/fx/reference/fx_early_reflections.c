#include "fx_early_reflections.h"
#include <string.h>
#define NONE 2u
/* Freeze the original per-tap wrap independently of the native FIR. */
static float reference_fir(legacy_time_fir *s,float x)
{
    s->ring[s->cursor]=x;s->cursor=(s->cursor+1u)&63u;
    float a=0;
    for(unsigned i=0;i<64;i++)a+=legacy_time_fir_coeff[i]*s->ring[(s->cursor+i)&63u];
    return a;
}

static void init_voice(fx_early_reflections_voice *v,unsigned mix,unsigned size,
                       unsigned enabled,unsigned tails,float dry)
{
    memset(v,0,sizeof *v);legacy_er_set_size(&v->dsp,(fx_u8)size);
    v->wet=v->target_wet=legacy_early_wet((fx_u8)mix);v->target_dry=legacy_rv_dry(mix);
    fx_tail_init(&v->tail);v->tail.enabled=enabled;v->tail.tails=tails;v->tail.dry=dry;
}
void fx_early_reflections_reset(fx_early_reflections *s)
{
    s->active=0;s->retiring=NONE;
    init_voice(&s->voice[0],s->mix,s->size,s->enabled,s->tails,1.f);
}
void fx_early_reflections_init(fx_early_reflections *s)
{memset(s,0,sizeof *s);s->mix=32;s->size=48;s->tails=1;fx_early_reflections_reset(s);}
int fx_early_reflections_active(const fx_early_reflections *s)
{return fx_tail_active(&s->voice[s->active].tail)||s->retiring!=NONE;}
int fx_early_reflections_set(fx_early_reflections *s,unsigned p,unsigned value)
{
    fx_early_reflections_voice *v=&s->voice[s->active];
    if(p==FX_ENABLE){
        if(value>1)return 0;
        if(value&&!fx_tail_active(&v->tail))init_voice(v,s->mix,s->size,0,s->tails,1.f);
        s->enabled=value;return fx_tail_set(&v->tail,p,value);
    }
    if(p==FX_TAILS){
        if(value>1)return 0;
        s->tails=value;(void)fx_tail_set(&v->tail,p,value);
        if(s->retiring!=NONE)(void)fx_tail_set(&s->voice[s->retiring].tail,p,value);
        return 1;
    }
    if(value>127)return 0;
    if(p==0){
        s->mix=value;v->target_wet=legacy_early_wet((fx_u8)value);
        v->target_dry=legacy_rv_dry(value);return 1;
    }
    if(p==1){
        float dry=v->tail.dry;
        if(value==s->size)return 1;
        if(fx_tail_active(&v->tail)){
            if(s->retiring!=NONE)return 0;
            (void)fx_tail_set(&v->tail,FX_ENABLE,0);
            s->retiring=s->active;s->active^=1u;v=&s->voice[s->active];
        }
        init_voice(v,s->mix,value,s->enabled,s->tails,dry);
        s->size=value;return 1;
    }
    return 0;
}
static legacy_er_pair tick(fx_early_reflections_voice *v,float mono)
{
    legacy_er_pair y;
    fx_tail_tick(&v->tail,v->target_dry);mono*=v->tail.send;
    if(!v->parity){v->wet=fx_approach(v->wet,v->target_wet);v->held=legacy_er_core(&v->dsp,mono);}
    v->parity^=1u;
    y.a=reference_fir(&v->fir[0],v->held.a*v->wet);
    y.b=reference_fir(&v->fir[1],v->held.b*v->wet);
    fx_tail_observe(&v->tail,mono,y.a,y.b,3u*FX_SAMPLE_RATE);
    return (legacy_er_pair){y.a*v->tail.wet,y.b*v->tail.wet};
}
int fx_early_reflections_process(fx_early_reflections *s,fx_block b)
{
    fx_early_reflections_voice *v=&s->voice[s->active];
    if(!fx_valid_block(b))return -1;
    if(!fx_early_reflections_active(s))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i];
        legacy_er_pair y={0,0};
        if(fx_tail_active(&v->tail))y=tick(v,.5f*l+.5f*r);
        if(s->retiring!=NONE){
            fx_early_reflections_voice *old=&s->voice[s->retiring];
            legacy_er_pair z=tick(old,0);
            y.a+=z.a;y.b+=z.b;if(!fx_tail_active(&old->tail))s->retiring=NONE;
        }
        b.left[i]=l*v->tail.dry+y.a;b.right[i]=r*v->tail.dry+y.b;
    }
    return 1;
}
