#include "fx_common.h"
#if CP100FX_FX_GATE || CP100FX_FX_SLOTS
#include <float.h>
#include <string.h>
#define FX_FADE_SAMPLES 128u
void fx_ramp_set(fx_ramp *r,float target,unsigned samples)
{
    if(target==r->target&&r->left)return;
    r->target=target;r->left=samples;
    if(!samples){r->value=target;r->delta=0.f;}
    else r->delta=(target-r->value)/(float)samples;
}
float fx_ramp_tick(fx_ramp *r)
{
    if(r->left){r->value+=r->delta;if(!--r->left)r->value=r->target;}
    return r->value;
}
void fx_mailbox_init(fx_mailbox *m)
{
    memset(m,0,sizeof *m);
}
int fx_request_enable(fx_mailbox *m,unsigned value)
{
    if(value>1u||m->status==CP100FX_FX_FAULT)return 0;
    m->requested=value;return 1;
}
int fx_can_publish(const fx_mailbox *m)
{return m->status!=CP100FX_FX_FAULT&&m->published==m->consumed;}
int fx_is_stopped(const fx_mailbox *m)
{
    return m->status==CP100FX_FX_OFF&&m->requested==0u&&
           m->published==m->consumed&&m->staged_enable==0u;
}
int fx_needs(const fx_mailbox *m)
{
    return m->status!=CP100FX_FX_FAULT&&
        (fx_pending(m)||m->active_enable||m->fade);
}
void fx_publish(fx_mailbox *m)
{
    /* A single foreground writer, one non-nested ISR reader. Control
     * staging is volatile; no overwrite until ISR acknowledges. */
    m->staged_enable=m->requested;
    ++m->published;
}
int fx_pending(const fx_mailbox *m)
{return !cp100fx_dsp_preset_held()&&m->published!=m->consumed;}
void fx_ack(fx_mailbox *m)
{
    m->active_enable=m->staged_enable;m->consumed=m->published;
}
int fx_render(fx_mailbox *m,cp100fx_dsp_block_t *b,fx_tick_fn tick,void *context)
{
    unsigned i,n=b->frames;
    float l[CP100FX_AUDIO_BLOCK_FRAMES],r[CP100FX_AUDIO_BLOCK_FRAMES];
    if(m->status==CP100FX_FX_FAULT)return 0;
    if(!m->active_enable&&!m->fade){m->status=CP100FX_FX_OFF;return 0;}
    if(!n||n>CP100FX_AUDIO_BLOCK_FRAMES){
        m->status=CP100FX_FX_FAULT;return -1;
    }
    m->status=CP100FX_FX_FADING;
    for(i=0;i<n;++i){
        fx_pair x={b->left[i],b->right[i]},y;
        if(!m->active_enable&&!m->fade){l[i]=x.l;r[i]=x.r;continue;}
        y=tick(context,x);
        if(m->active_enable){if(m->fade<FX_FADE_SAMPLES)++m->fade;}
        else if(m->fade)--m->fade;
        {
            float g=(float)m->fade/(float)FX_FADE_SAMPLES;
            l[i]=x.l+(y.l-x.l)*g;r[i]=x.r+(y.r-x.r)*g;
        }
        /* Reject a whole block, not just the nonfinite sample. Fault
         * latches until exclusive init/reset; state need not roll back. */
        if(!(l[i]<=FLT_MAX&&l[i]>=-FLT_MAX&&r[i]<=FLT_MAX&&r[i]>=-FLT_MAX)){
            m->fade=m->active_enable=0;m->status=CP100FX_FX_FAULT;return -1;
        }
    }
    for(i=0;i<n;++i){b->left[i]=l[i];b->right[i]=r[i];}
    m->status=m->fade==0u?CP100FX_FX_OFF:
        m->fade==FX_FADE_SAMPLES&&m->active_enable?CP100FX_FX_ACTIVE:CP100FX_FX_FADING;
    return 1;
}
#else
typedef int cp100fx_fx_common_disabled;
#endif
