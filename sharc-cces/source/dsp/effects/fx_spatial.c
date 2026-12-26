#include "fx_common.h"
#if CP100FX_FX_HOST_EXTENDED
#include "fx_delay_xfade.h"
#include "kernels/legacy_early_reflections.h"
#include "kernels/legacy_reverb.h"
#include <float.h>
#include <string.h>

/* Two host-only banks: one current, at most one retiring. No ring copies
 * or clears in audio. A third geometry request waits for the retiring
 * bank to become free. Target memory and concurrency admission pending. */
#define TIME_INDEX 66u
#define WORDS 67u
#define NONE 2u
#define FADE 128u
#define QUIET_PEAK 0.0000316227766f /* -90 dBFS */
typedef struct {
    unsigned mode,type,size,er_size,reverse,period,offset,predelay;
    unsigned dl_on,er_on,tails;
    float dl_dry,dl_wet,er_dry,er_wet,rv_dry,rv_wet,width,step,rv_step,rv_size_gain;
    legacy_delay_controls dl;
    legacy_first_order_coeff dl_hp,dl_lp,rv_hp,rv_lp;
    legacy_rvd_controls dc;
    legacy_rv_controls rc;
    legacy_rv_layout layout;
} spatial_control;
typedef union {
    struct {legacy_delay_port dl;legacy_er_port er;} de;
    legacy_rv_port rv;
} spatial_state;
typedef struct {
    spatial_state state;
    spatial_control target;
    fx_delay_heads heads;
    fx_ramp send,wet;
    unsigned parity,quiet,draining,forced,excited;
    float dry,dl_dry,er_dry;
} spatial_bank;
static spatial_bank banks[2];
static fx_mailbox mb;
static volatile unsigned raw[WORDS];
static unsigned applied[WORDS];
static volatile unsigned active_bank,retiring_bank,staged_bank;
static volatile spatial_control staged;
static fx_ramp dry_gain;
static volatile unsigned staged_rebuild;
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
/* Only a small coefficient snapshot is computed in foreground. */
static int prepare(spatial_control *c)
{
    legacy_delay_pan_t pan;
    float f,n,scale;
    unsigned sz;
    memset(c,0,sizeof *c);
    c->mode=raw[0];c->type=raw[49];c->size=raw[51];c->er_size=raw[33];
    c->reverse=raw[26];c->period=24u*raw[TIME_INDEX];
    c->offset=legacy_delay_offset_ticks(c->period,raw[23]);
    c->predelay=129u*raw[57];c->dl_on=raw[64];c->er_on=raw[65];
    c->tails=!(c->mode?raw[58]:raw[29]);
    c->dl_dry=c->dl_on?legacy_rv_dry(raw[16]):1.f;
    c->er_dry=c->er_on?legacy_rv_dry(raw[32]):1.f;
    c->dl_wet=legacy_delay_wet1((uint8_t)raw[16]);
    c->er_wet=legacy_early_wet((uint8_t)raw[32]);
    c->rv_dry=legacy_rv_dry(raw[48]);c->rv_wet=legacy_rv_wet(raw[48]);
    c->width=legacy_delay_modulation_amount((uint8_t)raw[24]);
    c->step=legacy_delay_modulation_step((uint8_t)raw[25]);
    c->dl.period=c->period;c->dl.second_offset=c->offset;
    c->dl.feedback=fminf(.999f,legacy_delay_feedback((uint8_t)raw[17]));
    c->dl.input_gain=1.f;c->dl.second_gain=legacy_delay_wet2((uint8_t)raw[21]);
    pan=legacy_delay_pan((uint8_t)raw[20]);c->dl.pan1_a=pan.a;c->dl.pan1_b=pan.b;
    pan=legacy_delay_pan((uint8_t)raw[22]);c->dl.pan2_a=pan.a;c->dl.pan2_b=pan.b;
    f=legacy_delay_hpf_argument((uint8_t)raw[19]);
    c->dl_hp=legacy_first_order(f,1);
    c->dl.hp=raw[19]?legacy_delay_filter_coeff(f,1):(legacy_first_order_coeff){1,0,0};
    f=legacy_delay_lpf_argument((uint8_t)raw[18]);
    c->dl_lp=legacy_first_order(f,0);
    c->dl.lp=raw[18]?legacy_delay_filter_coeff(f,0):(legacy_first_order_coeff){1,0,0};
    c->dl.hp_enabled=c->dl.lp_enabled=1;c->dl.reverse_mode=(int)c->reverse;
    c->rv_hp=legacy_first_order(legacy_delay_hpf_argument((uint8_t)raw[54]),1);
    c->rv_lp=legacy_first_order(legacy_delay_lpf_argument((uint8_t)raw[53]),0);
    if(c->mode==CP100FX_FX_SPACE_DL_ER)return 1;
    sz=legacy_rvd_size_word(c->size);n=legacy_rv_n(c->size);
    c->rv_size_gain=.5f+.01875f*(sz-24u);
    scale=c->size==127u?6.f:.3f+5.7f*n*n;
    legacy_rvd_lengths(&c->dc,legacy_rvd_scale(sz));
    legacy_rvd_gains(&c->dc,raw[50]);
    c->dc.damping=legacy_rvd_damping(raw[52]);
    c->rv_step=1.e-7f+3.937007875265408e-7f*raw[55];
    c->dc.phase_step=c->rv_step;
    c->rc.time=sqrtf(legacy_rv_n(raw[50]));
    c->rc.damp1=legacy_rv_n(127u-raw[52]);c->rc.damp2=legacy_rv_n(raw[52]);
    c->rc.diffusion=.7f*legacy_rv_n(127u-raw[56]);
    c->rc.width=c->type>=5?0:255.f*scale;
    legacy_rv_spring_time(&c->rc,raw[50]);
    return legacy_rvd_valid(&c->dc)&&(!c->type||legacy_rv_setup(&c->layout,c->type,scale));
}
static int structural(const spatial_control *a,const spatial_control *b)
{
    if(a->mode!=b->mode)return 1;
    if(a->mode==CP100FX_FX_SPACE_RV)
        return a->type!=b->type||a->size!=b->size||a->predelay!=b->predelay;
    return a->er_size!=b->er_size||a->reverse!=b->reverse||
        a->dl_on!=b->dl_on||a->er_on!=b->er_on||
        (a->reverse&&(a->period!=b->period||a->offset!=b->offset));
}
static void bank_init(spatial_bank *b,const spatial_control *c)
{
    memset(b,0,sizeof *b);b->target=*c;
    b->dl_dry=c->dl_dry;b->er_dry=c->er_dry;b->dry=c->rv_dry;
    if(c->mode==CP100FX_FX_SPACE_DL_ER){
        legacy_delay_port *d=&b->state.de.dl;legacy_er_port *e=&b->state.de.er;
        d->controls=c->dl;d->runtime.wet=c->dl_wet;
        d->runtime.width=c->width;d->runtime.step=c->step;d->runtime.tail=1;
        d->ret.hp=c->dl_hp;d->ret.lp=c->dl_lp;d->enabled=(int)c->dl_on;
        e->enabled=(int)c->er_on;e->wet=c->er_wet;e->dsp.ramp=1;
        legacy_er_set_size(&e->dsp,(uint8_t)c->er_size);
        fx_delay_heads_init(&b->heads,c->period,c->offset);
    }else{
        legacy_rv_port *r=&b->state.rv;
        r->enabled=1;r->ret.hp=c->rv_hp;r->ret.lp=c->rv_lp;
        r->runtime.type=c->type;r->runtime.layout=c->layout;
        r->runtime.dc=c->dc;r->runtime.cc=c->rc;
        r->runtime.size_gain=c->rv_size_gain;r->runtime.delay=c->predelay;
        r->runtime.phase_step=c->rv_step;r->runtime.wet_gain=c->rv_wet;
        r->runtime.fade.input=r->runtime.fade.tail=r->runtime.fade.wet=1.f;
    }
}
static int init(void)
{
    spatial_control c;unsigned i;
    fx_mailbox_init(&mb);defaults();
    for(i=0;i<WORDS;i++)applied[i]=raw[i];
    if(!prepare(&c))return -1;
    active_bank=0;retiring_bank=NONE;staged_bank=0;staged_rebuild=0;
    bank_init(&banks[0],&c);staged=c;
    dry_gain=(fx_ramp){1,1,0,0};return 1;
}
static int reset(void){return init();}
static int validate(unsigned module,unsigned p,unsigned v)
{
    (void)module;
    if(mb.status==CP100FX_FX_FAULT)return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE||p==CP100FX_FX_PARAM_TAILS||
       p==CP100FX_FX_PARAM_TYPE||p==64||p==65)return v<=1;
    if(p==CP100FX_FX_PARAM_TIME_MS)return v>0&&v<=2730;
    if(v>127)return 0;
    if(p>=16&&p<=29)return p!=27&&p!=28&&((p!=26&&p!=29)||v<=1);
    if(p>=32&&p<=33)return 1;
    if(p>=48&&p<=58)return (p!=49||v<=6)&&(p!=58||v<=1);
    return 0;
}
static int set(unsigned p,unsigned v)
{
    if(!validate(CP100FX_DSP_MODULE_SPATIAL,p,v))return 0;
    if(p==CP100FX_DSP_PARAM_ENABLE)return fx_request_enable(&mb,v);
    if(p==CP100FX_FX_PARAM_TAILS)raw[29]=raw[58]=!v;
    else if(p==CP100FX_FX_PARAM_TYPE)raw[0]=v;
    else if(p==CP100FX_FX_PARAM_TIME_MS)raw[TIME_INDEX]=v;
    else raw[p]=v;
    return 1;
}
static void rollback(unsigned module)
{
    (void)module;
    staged=banks[active_bank].target;staged_bank=active_bank;staged_rebuild=0;
}
int cp100fx_fx_spatial_view(fx_control_view *v)
{
    *v=(fx_control_view){&mb,raw,applied,WORDS,validate,rollback,retiring_bank==NONE};
    return 1;
}
void cp100fx_fx_spatial_service(void)
{
    spatial_control c,previous;unsigned i,changed=0,index;
    if(!fx_can_publish(&mb))return;
    for(i=0;i<WORDS;i++)if(raw[i]!=applied[i])changed=1;
    if(!changed&&mb.requested==mb.staged_enable)return;
    if(!prepare(&c)){if(!cp100fx_dsp_preset_held())mb.status=CP100FX_FX_FAULT;return;}
    previous=staged;
    index=active_bank;
    staged_rebuild=0;
    if(structural(&previous,&c)||(mb.requested&&mb.status==CP100FX_FX_OFF)){
        if(retiring_bank!=NONE){
            /* Do not discard an audible tail for a third geometry. Enable
             * and disable requests may still proceed using current setup. */
            /* An explicit hard-bypass/tails-off request must be able to
             * release the old bank even while a third topology is queued.
             * Never partially publish an atomic preset. */
            if(!cp100fx_dsp_preset_held()&&!c.tails&&previous.tails){
                previous.tails=0;staged=previous;staged_bank=index;fx_publish(&mb);
            }else if(mb.requested!=mb.staged_enable){staged_bank=index;fx_publish(&mb);}
            return;
        }
        index^=1u;bank_init(&banks[index],&c);staged_rebuild=1;
    }
    staged=c;staged_bank=index;
    for(i=0;i<WORDS;i++)applied[i]=raw[i];
    fx_publish(&mb);
}
unsigned cp100fx_fx_spatial_status(void){return mb.status;}
static int needs(void){return fx_needs(&mb)||mb.status==CP100FX_FX_FADING||mb.status==CP100FX_FX_TAIL||retiring_bank!=NONE;}
static void stop_bank(spatial_bank *b,int tails)
{
    b->draining=1;b->quiet=0;
    fx_ramp_set(&b->send,0.f,FADE);
    b->forced=!tails||!b->excited;
    if(b->forced)fx_ramp_set(&b->wet,0.f,FADE);
}
static void start_bank(spatial_bank *b)
{
    b->draining=b->forced=b->quiet=0;
    fx_ramp_set(&b->send,1.f,FADE);fx_ramp_set(&b->wet,1.f,FADE);
}
static float approach(float a,float b){return a+(b-a)*(1.f/128.f);}
static void coeff(legacy_first_order_coeff *a,legacy_first_order_coeff b)
{
    a->b0=approach(a->b0,b.b0);a->b1=approach(a->b1,b.b1);a->a1=approach(a->a1,b.a1);
}
#define SMOOTH(a,b) ((a)=approach((a),(b)))
static legacy_rv_pair bank_tick(spatial_bank *b,fx_pair x)
{
    spatial_control *c=&b->target;
    float send=fx_ramp_tick(&b->send),wet=fx_ramp_tick(&b->wet);
    float mono=(.5f*x.l+.5f*x.r)*send;
    legacy_rv_pair y={0,0};
    if(mono!=0)b->excited=1;
    if(c->mode==CP100FX_FX_SPACE_DL_ER){
        legacy_delay_port *d=&b->state.de.dl;legacy_er_port *e=&b->state.de.er;
        legacy_rv_pair dl={0,0},er={0,0};
        if(!b->parity){
            legacy_delay_controls *k=&d->controls;
            SMOOTH(k->feedback,c->dl.feedback);SMOOTH(k->second_gain,c->dl.second_gain);
            SMOOTH(k->pan1_a,c->dl.pan1_a);SMOOTH(k->pan1_b,c->dl.pan1_b);
            SMOOTH(k->pan2_a,c->dl.pan2_a);SMOOTH(k->pan2_b,c->dl.pan2_b);
            coeff(&k->hp,c->dl.hp);coeff(&k->lp,c->dl.lp);
            SMOOTH(d->runtime.wet,c->dl_wet);SMOOTH(d->runtime.width,c->width);
            SMOOTH(d->runtime.step,c->step);SMOOTH(e->wet,c->er_wet);
            SMOOTH(b->dl_dry,c->dl_dry);SMOOTH(b->er_dry,c->er_dry);
            if(c->dl_on){
                if(c->reverse){
                    d->io.send=(legacy_rv_pair){mono,mono};legacy_delay_port_foreground(d,0);
                }else{
                    legacy_rv_pair z;
                    float fb;
                    d->runtime.phase+=d->runtime.step;
                    if(d->runtime.phase>1)d->runtime.phase-=1.f;
                    z=fx_delay_heads_read(&b->heads,&d->dsp,d->runtime.width*
                        legacy_lfo_normalized((unsigned)(d->runtime.phase*65535.f)));
                    fb=legacy_first_order_tick(&d->dsp.hp,k->hp,z.a);
                    fb=legacy_first_order_tick(&d->dsp.lp,k->lp,fb);
                    d->dsp.ring[d->dsp.forward]=mono+fb*k->feedback;
                    d->dsp.forward=(d->dsp.forward+1u)&(LEGACY_DELAY_RING_WORDS-1u);
                    d->io.published=(legacy_rv_pair){
                        (z.a*k->pan1_a+z.b*k->pan2_a*k->second_gain)*d->runtime.wet,
                        (z.a*k->pan1_b+z.b*k->pan2_b*k->second_gain)*d->runtime.wet};
                }
            }
        }
        if(c->dl_on){coeff(&d->ret.hp,c->dl_hp);coeff(&d->ret.lp,c->dl_lp);dl=legacy_delay_port_return48(d);}
        if(c->er_on){
            if(!b->parity){
                float v=mono*b->dl_dry+dl.a+dl.b;
                e->io.send=(legacy_rv_pair){v,v};legacy_er_port_foreground(e);
            }
            er=legacy_er_port_return48(e);
        }
        y=(legacy_rv_pair){dl.a+er.a,dl.b+er.b};
    }else{
        legacy_rv_port *r=&b->state.rv;legacy_rv_runtime *k=&r->runtime;
        unsigned i;
        if(!b->parity){
            SMOOTH(k->wet_gain,c->rv_wet);SMOOTH(k->phase_step,c->rv_step);
            SMOOTH(k->dc.phase_step,c->dc.phase_step);SMOOTH(k->dc.damping,c->dc.damping);
            for(i=0;i<16;i++)SMOOTH(k->dc.gain[i],c->dc.gain[i]);
            SMOOTH(k->cc.time,c->rc.time);SMOOTH(k->cc.damp1,c->rc.damp1);
            SMOOTH(k->cc.damp2,c->rc.damp2);SMOOTH(k->cc.diffusion,c->rc.diffusion);
            for(i=0;i<7;i++)SMOOTH(k->cc.spring[i],c->rc.spring[i]);
            SMOOTH(b->dry,c->rv_dry);
            r->io.send=(legacy_rv_pair){mono,mono};legacy_rv_port_foreground(r);
        }
        coeff(&r->ret.hp,c->rv_hp);coeff(&r->ret.lp,c->rv_lp);
        y=legacy_rv_port_return48(r);
    }
    b->parity^=1u;
    if(b->draining&&!b->forced&&!b->send.left){
        unsigned hold=(c->mode?9u:3u)*CP100FX_FX_DESIGN_FS;
        if(fabsf(y.a)<QUIET_PEAK&&fabsf(y.b)<QUIET_PEAK)++b->quiet;
        else b->quiet=0;
        if(b->quiet>=hold){
            b->forced=1;fx_ramp_set(&b->wet,0.f,FADE);
        }
    }
    return (legacy_rv_pair){y.a*wet,y.b*wet};
}
#undef SMOOTH
static int done(const spatial_bank *b)
{return b->draining&&b->forced&&!b->send.left&&!b->wet.left&&b->wet.value==0.f;}
static int process(cp100fx_dsp_block_t *block)
{
    unsigned i,n=block->frames;
    float l[CP100FX_AUDIO_BLOCK_FRAMES],r[CP100FX_AUDIO_BLOCK_FRAMES];
    spatial_bank *b;
    if(mb.status==CP100FX_FX_FAULT)return 0;
    if(!n||n>CP100FX_AUDIO_BLOCK_FRAMES)return -1;
    if(fx_pending(&mb)){
        spatial_control c=staged;
        if(staged_rebuild){
            unsigned old=active_bank;
            if(mb.status!=CP100FX_FX_OFF){
                stop_bank(&banks[old],banks[old].target.tails);
                retiring_bank=old;
            }
            active_bank=staged_bank;
        }
        b=&banks[active_bank];
        b->target=c;
        if(c.mode==CP100FX_FX_SPACE_DL_ER&&!c.reverse)
            fx_delay_heads_request(&b->heads,c.period,c.offset);
        if(mb.staged_enable){
            if(!mb.active_enable||staged_rebuild)start_bank(b);
        }else if(mb.active_enable||staged_rebuild||!b->draining)
            stop_bank(b,c.tails);
        else if(!c.tails&&!b->forced){
            b->forced=1;fx_ramp_set(&b->wet,0.f,FADE);
        }
        if(!c.tails&&retiring_bank!=NONE&&!banks[retiring_bank].forced)
            stop_bank(&banks[retiring_bank],0);
        fx_ramp_set(&dry_gain,mb.staged_enable?
            (c.mode?c.rv_dry:c.dl_dry*c.er_dry):1.f,FADE);
        fx_ack(&mb);
    }
    b=&banks[active_bank];
    if(!mb.active_enable&&done(b)&&retiring_bank==NONE){
        mb.status=CP100FX_FX_OFF;return 0;
    }
    if(!mb.active_enable&&mb.status==CP100FX_FX_OFF&&retiring_bank==NONE)return 0;
    for(i=0;i<n;i++){
        fx_pair x={block->left[i],block->right[i]};
        legacy_rv_pair y={0,0};
        float dry=fx_ramp_tick(&dry_gain);
        if(mb.active_enable||!done(b))y=bank_tick(b,x);
        if(retiring_bank!=NONE){
            spatial_bank *old=&banks[retiring_bank];
            legacy_rv_pair t=bank_tick(old,(fx_pair){0,0});
            y.a+=t.a;y.b+=t.b;
            if(done(old))retiring_bank=NONE;
        }
        l[i]=x.l*dry+y.a;r[i]=x.r*dry+y.b;
        if(!(l[i]<=FLT_MAX&&l[i]>=-FLT_MAX&&r[i]<=FLT_MAX&&r[i]>=-FLT_MAX)){
            mb.status=CP100FX_FX_FAULT;retiring_bank=NONE;return -1;
        }
    }
    for(i=0;i<n;i++){block->left[i]=l[i];block->right[i]=r[i];}
    mb.status=mb.active_enable?(b->send.left||b->wet.left?CP100FX_FX_FADING:CP100FX_FX_ACTIVE):
        (done(b)&&retiring_bank==NONE?CP100FX_FX_OFF:
         b->send.left||b->forced?CP100FX_FX_FADING:CP100FX_FX_TAIL);
    return 1;
}
const cp100fx_dsp_module_t cp100fx_dsp_spatial={
    CP100FX_DSP_MODULE_SPATIAL,init,reset,needs,process,set
};
#else
typedef int cp100fx_fx_spatial_disabled;
#endif
