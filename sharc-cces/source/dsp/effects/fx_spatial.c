#include "fx_common.h"
#if CP100FX_FX_HOST_EXTENDED
#include "kernels/legacy_delay.h"
#include "kernels/legacy_early_reflections.h"
#include "kernels/legacy_reverb.h"
#include <string.h>

/* Exactly one spatial resource in the fixed graph. Host storage deliberately
 * overlays DL+ER and RV. Target requires explicit SDRAM/FIR admission.
 * All geometry/type changes occur only after ISR OFF acknowledgement. */
#define TIME_INDEX 66u
#define WORDS 67u
static fx_mailbox mb;
static volatile unsigned raw[WORDS];
static unsigned applied[WORDS];
static volatile unsigned staged_mode;
static unsigned mode,parity;
typedef union {
    struct {legacy_delay_port dl;legacy_er_port er;} de;
    legacy_rv_port rv;
} spatial_state;
static spatial_state state;
static float sine[LEGACY_DELAY_SINE_WORDS];
static unsigned tables_ready;
static void defaults(void)
{
    static const unsigned d[14]={32,48,0,0,63,0,63,64,0,0,0,0,0,0};
    static const unsigned r[11]={32,0,60,55,64,0,0,32,64,0,0};
    unsigned i;
    for(i=0;i<WORDS;i++)raw[i]=0;
    for(i=0;i<14;i++)raw[16+i]=d[i];
    raw[32]=32;raw[33]=48;
    for(i=0;i<11;i++)raw[48+i]=r[i];
    raw[64]=raw[65]=1;raw[TIME_INDEX]=400;
}
/* Foreground, exclusive OFF. No bulk memory work in audio process. */
static int configure(void)
{
    unsigned i,ms=raw[TIME_INDEX];
    memset(&state,0,sizeof state);parity=0;
    if(raw[0]==CP100FX_FX_SPACE_DL_ER){
        legacy_delay_port *d=&state.de.dl;legacy_er_port *e=&state.de.er;
        /* Period before offset and reverse-mode configuration. */
        if(!legacy_delay_port_set(d,11,(uint8_t)(ms>>8))||
           !legacy_delay_port_set(d,12,(uint8_t)ms))return 0;
        for(i=0;i<=10;i++)if(!legacy_delay_port_set(d,i,(uint8_t)raw[16+i]))return 0;
        (void)legacy_delay_port_set(d,13,(uint8_t)raw[29]);
        d->enabled=(int)raw[64];e->enabled=(int)raw[65];
        for(i=0;i<2;i++)if(!legacy_er_port_set(e,i,(uint8_t)raw[32+i]))return 0;
        d->runtime.tail=1.f;d->controls.input_gain=1.f;e->dsp.ramp=1.f;
    }else{
        legacy_rv_port *r=&state.rv;
        /* Initialize size before selecting common-mode geometry, then set
         * remaining controls. All long clears are here, never in ISR. */
        if(!legacy_rv_port_set(r,3,(uint8_t)raw[51]))return 0;
        if(!legacy_rv_port_set(r,1,(uint8_t)raw[49]))return 0;
        for(i=0;i<=10;i++)if(i!=1&&i!=3)
            if(!legacy_rv_port_set(r,i,(uint8_t)raw[48+i]))return 0;
        r->enabled=1;
        r->runtime.fade.input=r->runtime.fade.tail=r->runtime.fade.wet=1.f;
    }
    staged_mode=raw[0];return 1;
}
static int init(void)
{
    unsigned i;
    fx_mailbox_init(&mb);defaults();
    for(i=0;i<WORDS;i++)applied[i]=raw[i];
    if(!tables_ready){legacy_delay_make_sine(sine);tables_ready=1;}
    if(!configure())return -1;
    mode=staged_mode;return 1;
}
static int reset(void){int ok=configure();mode=staged_mode;return ok;}
static int set(unsigned p,unsigned v)
{
    if(p==CP100FX_DSP_PARAM_ENABLE)return fx_request_enable(&mb,v);
    if(!fx_is_stopped(&mb))return 0;
    if(p==CP100FX_FX_PARAM_TYPE){if(v>1)return 0;raw[0]=v;return 1;}
    if(p==CP100FX_FX_PARAM_TIME_MS){if(!v||v>2730)return 0;raw[TIME_INDEX]=v;return 1;}
    if(p==64||p==65){if(v>1)return 0;raw[p]=v;return 1;}
    if(v>127)return 0;
    if(p>=16&&p<=29){
        if(p==27||p==28||(p==26&&v>1))return 0;
    }else if(p>=32&&p<=33){
        /* ER mix/size */
    }else if(p>=48&&p<=58){
        if(p==49&&v>6)return 0;
    }else return 0;
    raw[p]=v;return 1;
}
void cp100fx_fx_spatial_service(void)
{
    unsigned i,changed=0;
    if(!fx_can_publish(&mb))return;
    for(i=0;i<WORDS;i++)if(raw[i]!=applied[i])changed=1;
    if(!changed&&mb.requested==mb.staged_enable)return;
    /* Re-enable after hard OFF starts fresh, not stale delay history.
     * Reversal during fade is continuous. */
    if(changed||(mb.requested&&!mb.staged_enable&&mb.status==CP100FX_FX_OFF)){
        if(mb.status!=CP100FX_FX_OFF||mb.staged_enable)return;
        if(!configure()){mb.status=CP100FX_FX_FAULT;return;}
        for(i=0;i<WORDS;i++)applied[i]=raw[i];
    }
    fx_publish(&mb);
}
unsigned cp100fx_fx_spatial_status(void){return mb.status;}
static int needs(void){return fx_needs(&mb);}
static fx_pair tick(void *unused,fx_pair x)
{
    legacy_rv_pair y;
    float mono=.5f*x.l+.5f*x.r;
    (void)unused;
    if(mode==CP100FX_FX_SPACE_DL_ER){
        legacy_delay_port *d=&state.de.dl;legacy_er_port *e=&state.de.er;
        legacy_rv_pair dl={0,0},er={0,0},dry;
        float g=legacy_delay_port_dry(d);
        if(d->enabled){
            if(!parity){d->io.send=(legacy_rv_pair){mono,mono};legacy_delay_port_foreground(d,sine);}
            dl=legacy_delay_port_return48(d);
        }
        dry=(legacy_rv_pair){x.l*g,x.r*g};
        if(e->enabled){
            if(!parity){
                float send=.5f*dry.a+.5f*dry.b+dl.a+dl.b;
                e->io.send=(legacy_rv_pair){send,send};legacy_er_port_foreground(e);
            }
            er=legacy_er_port_return48(e);
        }
        y=legacy_er_port_mix(e,dry,er);
        y.a+=dl.a;y.b+=dl.b;
    }else{
        legacy_rv_port *r=&state.rv;
        legacy_rv_pair wet;
        if(!parity){r->io.send=(legacy_rv_pair){mono,mono};legacy_rv_port_foreground(r);}
        wet=legacy_rv_port_return48(r);
        y=legacy_time_rv_mix((legacy_rv_pair){x.l,x.r},(legacy_rv_pair){0,0},wet,
                             legacy_rv_port_dry(r),1.f);
    }
    parity^=1u;
    return (fx_pair){y.a,y.b};
}
static int process(cp100fx_dsp_block_t *b)
{
    if(fx_pending(&mb)){mode=staged_mode;fx_ack(&mb);}
    return fx_render(&mb,b,tick,0);
}
const cp100fx_dsp_module_t cp100fx_dsp_spatial={
    CP100FX_DSP_MODULE_SPATIAL,init,reset,needs,process,set
};
#else
typedef int cp100fx_fx_spatial_disabled;
#endif
