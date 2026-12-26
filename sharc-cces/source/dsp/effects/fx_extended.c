#include "fx_common.h"
#if CP100FX_FX_HOST_EXTENDED
#include "kernels/legacy_preamp.h"
#include "kernels/legacy_power_amp.h"
#include "kernels/legacy_amp_banks.h"
#include "kernels/legacy_cabinet.h"
#include "kernels/legacy_master_eq.h"
#include "kernels/legacy_presence.h"
#include "kernels/legacy_tremolo.h"
#include "kernels/legacy_output.h"
#include <float.h>
#include <string.h>

enum {PREAMP,AMP,PRESENCE,CABINET,MASTER,TREMOLO,OUTPUT,COUNT};
#define WORDS 18u
#define TYPE_INDEX 16u
#define FREQ_INDEX 17u
typedef union {
    legacy_preamp_controls pr;
    legacy_amp_controls amp;
    legacy_presence_controls presence;
    legacy_cab_controls cab;
    legacy_master_controls master;
    legacy_tremolo_state tr;
} controls;
typedef struct {
    fx_mailbox mb;
    volatile unsigned raw[WORDS];
    unsigned applied[WORDS];
    unsigned kind;
    volatile controls staged;
    controls live;
    union {
        legacy_preamp_state pr[2];
        legacy_presence_state presence[2];
        legacy_master_state master[2];
        legacy_tremolo_state tr;
    } state;
} unit;
static unit units[COUNT];
static float amp_taps[1024],amp_history[2][1024];
static unsigned amp_cursor[2];
static float cab_taps[8192],cab_history[2][8192];
static unsigned cab_cursor[2],cab_count;
static const unsigned defaults[COUNT][WORDS]={
    {0,127,0,63,63,63}, /* PR */
    {32,0,80,0,0,0,0,0,0,0,0,0,0,0,0,0,8}, /* PA Flat */
    {0}, /* Presence */
    {127}, /* Cabinet */
    {24,24,24,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1000}, /* Master */
    {48,48,48,0,0,0,0} /* Tremolo */
};
static controls prepare(const unit *u)
{
    controls c;unsigned i;
    memset(&c,0,sizeof c);
    switch(u->kind){
    case PREAMP:
        (void)legacy_preamp_init(&c.pr,(uint8_t)u->raw[0],(uint8_t)u->raw[1],
              (uint8_t)u->raw[3],(uint8_t)u->raw[4],(uint8_t)u->raw[5]);
        c.pr.enabled=1;break;
    case AMP:
        (void)legacy_amp_set(&c.amp,0,(uint8_t)u->raw[0]);
        (void)legacy_amp_set(&c.amp,2,(uint8_t)u->raw[2]);
        c.amp.flat=u->raw[TYPE_INDEX]==8u;c.amp.enabled=1;break;
    case PRESENCE:(void)legacy_presence_set(&c.presence,(uint8_t)u->raw[0]);break;
    case CABINET:
        (void)legacy_cab_set(&c.cab,0,(uint8_t)u->raw[0]);c.cab.enabled=c.cab.wet=1;break;
    case MASTER:
        (void)legacy_master_init(&c.master,(float)u->raw[FREQ_INDEX]);
        (void)legacy_master_set(&c.master,8,(uint8_t)u->raw[0]);
        (void)legacy_master_set(&c.master,9,(uint8_t)u->raw[1]);
        (void)legacy_master_set(&c.master,11,(uint8_t)u->raw[2]);
        c.master.enabled=1;break;
    case TREMOLO:
        legacy_tremolo_init(&c.tr);
        for(i=0;i<4;i++)(void)legacy_tremolo_set(&c.tr,i,(uint8_t)u->raw[i]);
        (void)legacy_tremolo_set(&c.tr,6,(uint8_t)u->raw[6]);
        if(u->raw[TYPE_INDEX]){
            unsigned ms=u->raw[TYPE_INDEX];
            (void)legacy_tremolo_set(&c.tr,4,(uint8_t)(ms>>8));
            (void)legacy_tremolo_set(&c.tr,5,(uint8_t)ms);
        }
        c.tr.enabled=1;break;
    }
    return c;
}
static void state_reset(unit *u)
{
    memset(&u->state,0,sizeof u->state);
    switch(u->kind){
    case AMP:memset(amp_history,0,sizeof amp_history);amp_cursor[0]=amp_cursor[1]=0;break;
    case CABINET:memset(cab_history,0,sizeof cab_history);cab_cursor[0]=cab_cursor[1]=0;break;
    case TREMOLO:legacy_tremolo_init(&u->state.tr);break;
    }
}
static int unit_init(unsigned kind)
{
    unit *u=&units[kind];unsigned i;
    fx_mailbox_init(&u->mb);u->kind=kind;
    for(i=0;i<WORDS;i++)u->raw[i]=u->applied[i]=defaults[kind][i];
    if(kind==CABINET)cab_count=0;
    u->live=prepare(u);u->staged=u->live;return 1;
}
static int unit_validate(unit *u,unsigned p,unsigned v)
{
    unsigned k=u->kind;
    if(u->mb.status==CP100FX_FX_FAULT)return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE)return v<=1&&!(k==CABINET&&v&&!cab_count);
    if(k==AMP&&p==CP100FX_FX_PARAM_TYPE)return v<=22&&fx_is_stopped(&u->mb);
    if(k==MASTER&&p==CP100FX_FX_PARAM_FREQUENCY_HZ)return v>0&&v<24000u;
    if(k==TREMOLO&&p==CP100FX_FX_PARAM_TIME_MS)return v<=65535u;
    if(p<16||p>=32||v>127)return 0;
    p-=16;
    switch(k){
    case PREAMP:return p<6;
    case AMP:return p==0||p==2;
    case PRESENCE:case CABINET:return p==0;
    case MASTER:return p<3;
    case TREMOLO:return p<=6&&p!=4&&p!=5&&(p!=3||v<=1)&&(p!=6||v<=2);
    default:return 0;
    }
}
static int unit_set(unit *u,unsigned p,unsigned v)
{
    if(!unit_validate(u,p,v))return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE)return fx_request_enable(&u->mb,v);
    if(p==CP100FX_FX_PARAM_TYPE||p==CP100FX_FX_PARAM_TIME_MS)u->raw[TYPE_INDEX]=v;
    else if(p==CP100FX_FX_PARAM_FREQUENCY_HZ)u->raw[FREQ_INDEX]=v;
    else u->raw[p-16]=v;
    return 1;
}
static int unit_check(unsigned id,unsigned p,unsigned v)
{return unit_validate(&units[id-CP100FX_DSP_MODULE_PREAMP],p,v);}
static void unit_rollback(unsigned id)
{
    unit *u=&units[id-CP100FX_DSP_MODULE_PREAMP];
    if(u->kind==AMP&&u->mb.status==CP100FX_FX_OFF){
        int flat;
        (void)legacy_amp_select_builtin(amp_taps,u->raw[TYPE_INDEX],&flat);
    }
    u->staged=u->live;
}
int cp100fx_fx_extended_view(unsigned id,fx_control_view *v)
{
    unit *u;
    if(id<CP100FX_DSP_MODULE_PREAMP||id>CP100FX_DSP_MODULE_OUTPUT)return 0;
    u=&units[id-CP100FX_DSP_MODULE_PREAMP];
    *v=(fx_control_view){&u->mb,u->raw,u->applied,WORDS,unit_check,unit_rollback,1};
    return 1;
}
static void unit_service(unit *u)
{
    unsigned i,changed=u->mb.requested!=u->mb.staged_enable;
    if(!fx_can_publish(&u->mb))return;
    for(i=0;i<WORDS;i++)if(u->raw[i]!=u->applied[i])changed=1;
    if(!changed)return;
    if(u->kind==AMP&&u->raw[TYPE_INDEX]!=u->applied[TYPE_INDEX]){
        int flat;
        if(u->mb.status!=CP100FX_FX_OFF||u->mb.staged_enable)return;
        if(!legacy_amp_select_builtin(amp_taps,u->raw[TYPE_INDEX],&flat))return;
        state_reset(u);
    }
    /* Clear the histories only while ISR has acknowledged OFF and prior
     * enable publication is consumed. Fade reversal never resets. */
    if((u->kind==AMP||u->kind==CABINET)&&u->mb.requested&&
       !u->mb.staged_enable&&u->mb.status==CP100FX_FX_OFF)state_reset(u);
    u->staged=prepare(u);
    for(i=0;i<WORDS;i++)u->applied[i]=u->raw[i];
    fx_publish(&u->mb);
}
static fx_pair tick(void *context,fx_pair x)
{
    unit *u=context;controls *c=&u->live;
    float a=x.l,b=x.r;
    switch(u->kind){
    case PREAMP:
        a=legacy_preamp_process(&u->state.pr[0],&c->pr,a);
        b=legacy_preamp_process(&u->state.pr[1],&c->pr,b);break;
    case AMP:{
        legacy_amp_controls *p=&c->amp;
        a=legacy_amp_clip(a*p->master)*p->level*p->compensation;
        b=legacy_amp_clip(b*p->master)*p->level*p->compensation;
        if(!p->flat){
            a=legacy_ir_direct_tick(amp_history[0],&amp_cursor[0],amp_taps,1024,a);
            b=legacy_ir_direct_tick(amp_history[1],&amp_cursor[1],amp_taps,1024,b);
        }break;
    }
    case PRESENCE:
        a=legacy_presence_process(&u->state.presence[0],&c->presence,1,a);
        b=legacy_presence_process(&u->state.presence[1],&c->presence,1,b);break;
    case CABINET:
        if(cab_count){
            a=legacy_ir_direct_tick(cab_history[0],&cab_cursor[0],cab_taps,cab_count,a)*c->cab.volume;
            b=legacy_ir_direct_tick(cab_history[1],&cab_cursor[1],cab_taps,cab_count,b)*c->cab.volume;
        }break;
    case MASTER:
        a=legacy_master_process(&u->state.master[0],&c->master,a);
        b=legacy_master_process(&u->state.master[1],&c->master,b);break;
    case TREMOLO:{
        legacy_tremolo_pair y=legacy_tremolo_process(&u->state.tr,(legacy_tremolo_pair){a,b},0);
        a=y.a;b=y.b;break;
    }
    case OUTPUT:a=legacy_output_clip(a);b=legacy_output_clip(b);break;
    }
    return (fx_pair){a,b};
}
static int unit_process(unit *u,cp100fx_dsp_block_t *b)
{
    if(fx_pending(&u->mb)){
        u->live=u->staged;
        if(u->kind==TREMOLO){
            legacy_tremolo_state *s=&u->state.tr,*c=&u->live.tr;
            s->step=c->step;s->depth=c->depth;s->mod=c->mod;s->type=c->type;
            s->stereo=c->stereo;s->time_ms=c->time_ms;s->enabled=1;
        }
        fx_ack(&u->mb);
    }
    return fx_render(&u->mb,b,tick,u);
}
#define UNIT_API(prefix,kind,id) \
static int prefix##_init(void){return unit_init(kind);} \
static int prefix##_reset(void){state_reset(&units[kind]);return 1;} \
static int prefix##_needs(void){return fx_needs(&units[kind].mb);} \
static int prefix##_process(cp100fx_dsp_block_t *b){return unit_process(&units[kind],b);} \
static int prefix##_set(unsigned p,unsigned v){return unit_set(&units[kind],p,v);} \
const cp100fx_dsp_module_t cp100fx_dsp_##prefix={id,prefix##_init,prefix##_reset,prefix##_needs,prefix##_process,prefix##_set}
UNIT_API(preamp,PREAMP,CP100FX_DSP_MODULE_PREAMP);
UNIT_API(power_amp,AMP,CP100FX_DSP_MODULE_POWER_AMP);
UNIT_API(presence,PRESENCE,CP100FX_DSP_MODULE_PRESENCE);
UNIT_API(cabinet,CABINET,CP100FX_DSP_MODULE_CABINET);
UNIT_API(master_eq,MASTER,CP100FX_DSP_MODULE_MASTER_EQ);
UNIT_API(tremolo,TREMOLO,CP100FX_DSP_MODULE_TREMOLO);
UNIT_API(output,OUTPUT,CP100FX_DSP_MODULE_OUTPUT);
void cp100fx_fx_extended_service(void){unsigned i;for(i=0;i<COUNT;i++)unit_service(&units[i]);}
unsigned cp100fx_fx_extended_status(unsigned id)
{
    if(id<CP100FX_DSP_MODULE_PREAMP||id>CP100FX_DSP_MODULE_OUTPUT)return CP100FX_FX_OFF;
    return units[id-CP100FX_DSP_MODULE_PREAMP].mb.status;
}
int cp100fx_fx_cabinet_load(const float *taps,unsigned count)
{
    unsigned i;
    if(cp100fx_dsp_preset_busy()||!taps||!count||count>8192||!fx_is_stopped(&units[CABINET].mb))return 0;
    for(i=0;i<count;i++)if(!(taps[i]<=FLT_MAX&&taps[i]>=-FLT_MAX))return 0;
    for(i=0;i<count;i++)cab_taps[i]=taps[i];
    cab_count=count;state_reset(&units[CABINET]);return 1;
}
#else
typedef int cp100fx_fx_extended_disabled;
#endif
