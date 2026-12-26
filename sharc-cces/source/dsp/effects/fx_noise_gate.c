#include "fx_common.h"
#if CP100FX_FX_GATE
#include <math.h>
typedef struct {float threshold,attack,decay,release;} gate_controls;
static fx_mailbox mailbox;
static volatile unsigned raw[3];
static unsigned applied[3];
static volatile gate_controls staged;
static gate_controls live;
static float envelope,gain;
static unsigned open;
static gate_controls prepare(void)
{
    float fs=(float)CP100FX_FX_DESIGN_FS;
    int db=-(int)(17.f+70.f*(127.f-(float)raw[0])/127.f);
    gate_controls c;
    c.threshold=expf(.1151292546497022f*(float)db);
    c.attack=1000.f/(fs*(10.f*(float)raw[1]+1.f));
    c.decay=1000.f/(fs*(10.f*(float)raw[2]+10.f));
    /* Peak detector release ~10 ms, with 20% hysteresis. Unlike MONO,
     * a steady signal does not reset the detector every other sample. */
    c.release=expf(-100.f/fs);
    return c;
}
static int init(void)
{
    fx_mailbox_init(&mailbox);
    raw[0]=applied[0]=64;raw[1]=applied[1]=0;raw[2]=applied[2]=8;
    live=prepare();staged=live;return 1;
}
static int reset(void){envelope=gain=0.f;open=0;return 1;}
static int validate(unsigned module,unsigned p,unsigned v)
{
    (void)module;
    if(mailbox.status==CP100FX_FX_FAULT)return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE)return v<=1;
    return p>=16&&p<=18&&v<=127;
}
static int set(unsigned p,unsigned v)
{
    if(!validate(CP100FX_DSP_MODULE_GATE,p,v))return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE)return fx_request_enable(&mailbox,v);
    raw[p-16]=v;return 1;
}
int cp100fx_fx_gate_view(fx_control_view *v)
{
    *v=(fx_control_view){&mailbox,raw,applied,3,validate,0,1};return 1;
}
void cp100fx_fx_gate_service(void)
{
    unsigned i,changed=mailbox.requested!=mailbox.staged_enable;
    if(!fx_can_publish(&mailbox))return;
    for(i=0;i<3;i++)if(raw[i]!=applied[i])changed=1;
    if(!changed)return;
    staged=prepare();
    for(i=0;i<3;i++)applied[i]=raw[i];
    fx_publish(&mailbox);
}
unsigned cp100fx_fx_gate_status(void){return mailbox.status;}
static int needs(void){return fx_needs(&mailbox);}
static fx_pair tick(void *unused,fx_pair x)
{
    float a=fmaxf(fabsf(x.l),fabsf(x.r));(void)unused;
    envelope=fmaxf(a,envelope*live.release);
    if(open){if(envelope<.8f*live.threshold)open=0;}
    else if(envelope>=live.threshold)open=1;
    gain=open?fminf(1.f,gain+live.attack):fmaxf(0.f,gain-live.decay);
    return (fx_pair){x.l*gain,x.r*gain};
}
static int process(cp100fx_dsp_block_t *b)
{
    if(fx_pending(&mailbox)){live=staged;fx_ack(&mailbox);}
    return fx_render(&mailbox,b,tick,0);
}
const cp100fx_dsp_module_t cp100fx_dsp_gate={
    CP100FX_DSP_MODULE_GATE,init,reset,needs,process,set
};
#else
typedef int cp100fx_fx_gate_disabled;
#endif
