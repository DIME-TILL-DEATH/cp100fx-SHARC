/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_tremolo.h"
#include "../common/legacy_dsp_utils.h"
#include <string.h>


void legacy_tremolo_init(legacy_tremolo_state *s)
{
    *s=(legacy_tremolo_state){0};
    s->step=0.00001f;s->mod.shaping=.01f;
    s->target=s->gain=(legacy_tremolo_pair){1,1};
}

int legacy_tremolo_set(legacy_tremolo_state *s,unsigned pos,fx_u8 v)
{
    switch(pos){
    case 0:if(v>127)return 0;s->depth=legacy_tremolo_intensity(v);break;
    case 1:if(v>127)return 0;s->step=legacy_tremolo_rate_step(v);break;
    case 2:if(v>127)return 0;s->mod=legacy_tremolo_lfo_mod(v);break;
    case 3:if(v>1)return 0;s->stereo=v;break;
    case 4:s->time_ms=(fx_u16)((unsigned)v<<8);break;
    case 5:{fx_u16 t=(fx_u16)((s->time_ms+v)&65535u);if(!t)return 0;s->time_ms=t;s->step=legacy_tremolo_time_step(t);break;}
    case 6:if(v>2)return 0;s->type=v;break;
    default:return 0;
    }
    return 1;
}

float legacy_tremolo_sine(float p,float shape,const float *bipolar)
{
    unsigned index=(unsigned)(65535.0f*p);
    float v=bipolar?bipolar[index]:legacy_lfo_bipolar(index);
    return .5f*(1.0f+(1.0f+shape)*(v/(shape+fabsf(v))));
}

float legacy_tremolo_smooth(float g,float target)
{
    if(g<target)return fminf(target,g+.01f);
    if(g>target)g=fmaxf(target,g-.01f);
    return g;
}

static float saw_exponent(float m)
{
    return m<.5f?1.0f-1.5f*m:1.0f-1.5f*(m-.5f);
}

static float saw_wave(float p,float m,float exponent)
{
    return powf(m<.5f?1-p:p,exponent);
}

void legacy_tremolo_tick(legacy_tremolo_state *s,const float *bipolar)
{
    s->phase+=s->step;if(s->phase>1)s->phase=0;
    s->phase_b=s->phase+.5f;if(s->phase_b>1)s->phase_b-=1;
    float p=s->phase,q=s->phase_b;
    if(s->type==0){
        s->wave.a=legacy_tremolo_sine(p,s->mod.shaping,bipolar);
        s->wave.b=legacy_tremolo_sine(q,s->mod.shaping,bipolar);
    }else if(s->type==1){
        s->wave.a=p>=s->mod.threshold;s->wave.b=q>=s->mod.threshold;
    }else{
        float m=s->mod.normalized;
        float exponent=saw_exponent(m);
        s->wave.a=saw_wave(p,m,exponent);s->wave.b=saw_wave(q,m,exponent);
    }
    s->target.a=1.5f-s->depth*s->wave.a;
    s->target.b=1.5f-s->depth*s->wave.b;
    if(!s->enabled){s->gain=(legacy_tremolo_pair){1,1};return;}
    if(!s->stereo)s->target.b=s->target.a;
    s->gain.a=legacy_tremolo_smooth(s->gain.a,s->target.a);
    s->gain.b=legacy_tremolo_smooth(s->gain.b,s->target.b);
}

legacy_tremolo_pair legacy_tremolo_process(legacy_tremolo_state *s,legacy_tremolo_pair in,const float *bipolar)
{
    if(s->enabled)legacy_tremolo_tick(s,bipolar);
    else s->gain=(legacy_tremolo_pair){1,1};
    return (legacy_tremolo_pair){in.a*s->gain.a,in.b*s->gain.b};
}

float legacy_tremolo_intensity(fx_u8 value)
{
    /* SW 0x12D832..0x12D852; sqrt-helper identification inferred. */
    return sqrtf((float)value) * (1.5f / sqrtf(127.0f));
}

float legacy_tremolo_rate_step(fx_u8 value)
{
    /* SW 0x12D85C..0x12D889. Preserve scale-before-product ordering. */
    const float scale = 0.0003f / powf(127.0f, 2.0f);
    return powf((float)value, 2.0f) * scale + 0.000001f;
}

float legacy_tremolo_time_step(fx_u16 milliseconds)
{
    /* SW 0x12D8F5..0x12D909; original zero-time behavior not established. */
    return 0.02083333395421505f / (float)milliseconds;
}

legacy_tremolo_modulation legacy_tremolo_lfo_mod(fx_u8 value)
{
    /* SW 0x12D891..0x12D8D2. E4BF2 may change during waveform processing. */
    const float v = (float)value;
    const float scale = 20.0f / powf(127.0f, 8.0f);
    legacy_tremolo_modulation out;
    out.shaping = powf(127.0f - v, 8.0f) * scale + 0.0005f;
    out.normalized = v * 0.007874015718698502f;
    out.threshold = v * 0.006299212574958801f + 0.1f;
    return out;
}

float legacy_tremolo_tick_mono(float *phase,float *gain,float step,float depth,
    legacy_tremolo_modulation mod,unsigned type,float in,const float *bipolar)
{
    float p=*phase+step, wave;
    if(p>1)p=0;
    *phase=p;
    if(type==0)wave=legacy_tremolo_sine(p,mod.shaping,bipolar);
    else if(type==1)wave=p>=mod.threshold;
    else wave=saw_wave(p,mod.normalized,saw_exponent(mod.normalized));
    *gain=legacy_tremolo_smooth(*gain,1.5f-depth*wave);
    return in*(*gain);
}
