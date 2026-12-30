#include "fx_cabinet.h"
#include <string.h>
#include <float.h>
#include "kernels/legacy_dsp_utils.h"
void fx_cabinet_init(fx_cabinet *s)
{memset(s,0,sizeof *s);s->volume=s->target_volume=1.f;}
void fx_cabinet_reset(fx_cabinet *s)
{memset(s->history,0,sizeof s->history);s->cursor=s->remaining=0;s->sw.mix=0;}
int fx_cabinet_set(fx_cabinet *s,unsigned p,unsigned v)
{
    if(p==FX_ENABLE){
        if(v>1||(v&&!s->count[s->active]))return 0;
        if(v&&!fx_switch_active(&s->sw))fx_cabinet_reset(s);
        return fx_switch_set(&s->sw,v);
    }
    if(p!=0||v>127)return 0;
    s->target_volume=legacy_ctrl_volume((uint8_t)v);return 1;
}
int fx_cabinet_stage(fx_cabinet *s,const float *taps,unsigned count)
{
    unsigned bank=s->active^1u;
    if(s->remaining||!taps||!count||count>FX_CABINET_TAPS)return 0;
    for(unsigned i=0;i<count;i++)if(!(taps[i]<=FLT_MAX&&taps[i]>=-FLT_MAX))return 0;
    memcpy(s->taps[bank],taps,count*sizeof(float));s->count[bank]=count;s->staged=1;return 1;
}
int fx_cabinet_commit(fx_cabinet *s)
{
    if(!s->staged||s->remaining)return 0;
    s->previous=s->active;s->active^=1u;s->staged=0;
    s->remaining=fx_switch_active(&s->sw)&&s->count[s->previous]?FX_FADE_FRAMES:0;
    return 1;
}
static float dot(const fx_cabinet *s,unsigned ch,unsigned bank)
{
    unsigned j=s->cursor;float y=0.f;
    for(unsigned i=0;i<s->count[bank];i++){
        y+=s->taps[bank][i]*s->history[ch][j];j=(j-1u)&(FX_CABINET_TAPS-1u);
    }
    return y;
}
int fx_cabinet_process(fx_cabinet *s,fx_block b)
{
    if(!fx_valid_block(b))return -1;
    if(!fx_switch_active(&s->sw))return 0;
    for(unsigned i=0;i<b.frames;i++){
        float l=b.left[i],r=b.right[i],a,z,g;
        if(!fx_switch_active(&s->sw)){s->remaining=0;break;}
        s->history[0][s->cursor]=l;s->history[1][s->cursor]=r;
        a=dot(s,0,s->active);z=dot(s,1,s->active);
        if(s->remaining){
            g=(float)(FX_FADE_FRAMES-s->remaining+1u)/FX_FADE_FRAMES;
            a=fx_mix(dot(s,0,s->previous),a,g);z=fx_mix(dot(s,1,s->previous),z,g);
            --s->remaining;
        }
        s->cursor=(s->cursor+1u)&(FX_CABINET_TAPS-1u);
        s->volume=fx_approach(s->volume,s->target_volume);g=fx_switch_tick(&s->sw);
        b.left[i]=fx_mix(l,a*s->volume,g);b.right[i]=fx_mix(r,z*s->volume,g);
        if(!fx_switch_active(&s->sw))s->remaining=0;
    }
    return 1;
}
