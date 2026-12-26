#include "dsp_chain.h"
#include "dsp_nam.h"
#include "effects/dsp_fx.h"
#include "effects/fx_common.h"
#include "../audio/audio.h"
#include "../config.h"
#include "../nam/pipeline/nam_profile_mode.h"

/* Fixed order, no runtime allocation or graph edits. Add module descriptors
 * here as their resource and channel contracts are implemented. */
static const cp100fx_dsp_module_t *const modules[] = {
#if !CP100FX_NAM_PROFILE
#if CP100FX_FX_GATE
    &cp100fx_dsp_gate,
#endif
#if CP100FX_FX_SLOTS
    &cp100fx_dsp_fx_pre,
#endif
#if CP100FX_FX_HOST_EXTENDED
    &cp100fx_dsp_preamp,
    &cp100fx_dsp_power_amp,
    &cp100fx_dsp_presence,
#endif
    &cp100fx_dsp_nam,
#if CP100FX_FX_HOST_EXTENDED
    &cp100fx_dsp_cabinet,
#endif
#if CP100FX_FX_SLOTS
    &cp100fx_dsp_fx_post,
#endif
#if CP100FX_FX_HOST_EXTENDED
    &cp100fx_dsp_master_eq,
    &cp100fx_dsp_spatial,
    &cp100fx_dsp_tremolo,
    &cp100fx_dsp_output,
#endif
#endif
    0
};
#pragma align _LONG
static float left[CP100FX_AUDIO_BLOCK_FRAMES];
#pragma align _LONG
static float right[CP100FX_AUDIO_BLOCK_FRAMES];

volatile unsigned int cp100fx_dsp_output_clips;
volatile unsigned int cp100fx_dsp_output_invalid;

/* Single foreground writer and one non-nested audio ISR. Barrier is
 * raised before any module's control snapshot is prepared. The ISR can
 * continue to render the previous configuration while foreground works.
 * Publication of READY is last; only an actual complete block can release
 * the barrier. A failed prepare cancels all invisible publications. */
static volatile unsigned preset_hold,preset_ready,preset_applied,preset_rejected;
static volatile unsigned preset_cancel;
#if !CP100FX_NAM_PROFILE
static unsigned preset_nam_mask,preset_nam[3];
#endif
#if !CP100FX_NAM_PROFILE && (CP100FX_FX_GATE || CP100FX_FX_SLOTS)
#define PRESET_HAS_FX 1
#define PRESET_VIEWS (CP100FX_FX_HOST_EXTENDED?11u:(CP100FX_FX_GATE+2u*CP100FX_FX_SLOTS))
#define PRESET_WORDS (CP100FX_FX_HOST_EXTENDED?640u:(3u*CP100FX_FX_GATE+386u*CP100FX_FX_SLOTS))
typedef struct {
    fx_control_view v;
    unsigned id,offset,requested,touched;
} preset_view;
static preset_view views[PRESET_VIEWS];
static unsigned saved[PRESET_WORDS],view_count;
static int control_view(unsigned id,fx_control_view *v)
{
#if CP100FX_FX_GATE
    if(id==CP100FX_DSP_MODULE_GATE)return cp100fx_fx_gate_view(v);
#endif
#if CP100FX_FX_SLOTS
    if(id==CP100FX_DSP_MODULE_FX_PRE||id==CP100FX_DSP_MODULE_FX_POST)return cp100fx_fx_slots_view(id,v);
#endif
#if CP100FX_FX_HOST_EXTENDED
    if(id==CP100FX_DSP_MODULE_SPATIAL)return cp100fx_fx_spatial_view(v);
    return cp100fx_fx_extended_view(id,v);
#else
    (void)id;(void)v;return 0;
#endif
}
static int prepared(const fx_control_view *v)
{
    unsigned j;
    if(v->mb->status==CP100FX_FX_FAULT||v->mb->requested!=v->mb->staged_enable)return 0;
    for(j=0;j<v->count;j++)if(v->raw[j]!=v->applied[j])return 0;
    return 1;
}
static int capture_views(void)
{
    unsigned i,j,offset=0;
    view_count=0;
    for(i=0;modules[i];i++){
        fx_control_view v;
        if(!control_view(modules[i]->id,&v))continue;
        if(view_count>=PRESET_VIEWS||v.count>PRESET_WORDS-offset||
           v.mb->published!=v.mb->consumed||!prepared(&v))return 0;
        views[view_count++]=(preset_view){v,modules[i]->id,offset,v.mb->requested,0};
        for(j=0;j<v.count;j++)saved[offset+j]=v.raw[j];
        offset+=v.count;
    }
    return 1;
}
static preset_view *find_view(unsigned id)
{
    unsigned i;
    for(i=0;i<view_count;i++)if(views[i].id==id)return &views[i];
    return 0;
}
static void cancel_views(void)
{
    unsigned i,j;
    for(i=0;i<view_count;i++)if(views[i].touched){
        preset_view *s=&views[i];fx_control_view *v=&s->v;
        for(j=0;j<v->count;j++)v->raw[j]=v->applied[j]=saved[s->offset+j];
        v->mb->requested=v->mb->staged_enable=s->requested;
        v->mb->published=v->mb->consumed;
        if(v->rollback)v->rollback(s->id);
    }
}
#else
#define PRESET_HAS_FX 0
#endif
unsigned cp100fx_dsp_preset_pending(void){return preset_ready;}
unsigned cp100fx_dsp_preset_applied(void){return preset_applied;}
unsigned cp100fx_dsp_preset_rejected(void){return preset_rejected;}
int cp100fx_dsp_preset_busy(void){return preset_hold||preset_ready||preset_cancel;}
int cp100fx_dsp_preset_held(void){return preset_hold!=0;}
static const cp100fx_dsp_module_t *find_module(unsigned id)
{
    unsigned i;
    for(i=0;modules[i];i++)if(modules[i]->id==id)return modules[i];
    return 0;
}
static void service_effects(void);
int cp100fx_dsp_preset_submit(unsigned id,const cp100fx_dsp_preset_param *p,unsigned count)
{
    unsigned i,j,pass;
    if(!id||!p||!count||count>CP100FX_DSP_PRESET_MAX_PARAMS||cp100fx_dsp_preset_busy())return 0;
#if PRESET_HAS_FX
    if(!capture_views())return 0;
#endif
#if !CP100FX_NAM_PROFILE
    preset_nam_mask=0;
#endif
    /* Validate without changing any active or staged controls. */
    for(i=0;i<count;i++){
        if(!find_module(p[i].module))return 0;
        for(j=0;j<i;j++)if(p[j].module==p[i].module&&p[j].parameter==p[i].parameter)return 0;
#if !CP100FX_NAM_PROFILE
        if(p[i].module==CP100FX_DSP_MODULE_NAM){
            if(p[i].parameter>CP100FX_DSP_PARAM_INPUT||p[i].value>1)return 0;
            if(p[i].parameter==CP100FX_DSP_PARAM_ENABLE&&p[i].value&&cp100fx_nam_audio_status!=2)return 0;
            preset_nam[p[i].parameter]=p[i].value;preset_nam_mask|=1u<<p[i].parameter;
            continue;
        }
#endif
#if PRESET_HAS_FX
        {
            preset_view *s=find_view(p[i].module);
            if(!s||!s->v.resource_ready||!s->v.validate(p[i].module,p[i].parameter,p[i].value))return 0;
            s->touched=1;
        }
#else
        return 0;
#endif
    }
    preset_hold=1;
    /* Type/controls before ENABLE regardless of list order. All writes are
     * private requests while the ISR sees the held barrier. */
    for(pass=0;pass<2;pass++)for(i=0;i<count;i++){
        const cp100fx_dsp_module_t *m;
        if((p[i].parameter==CP100FX_DSP_PARAM_ENABLE)!=pass)continue;
        if(p[i].module==CP100FX_DSP_MODULE_NAM)continue;
        m=find_module(p[i].module);
        if(!m->set_parameter(p[i].parameter,p[i].value))goto reject;
    }
    service_effects();
#if PRESET_HAS_FX
    for(i=0;i<view_count;i++)if(views[i].touched&&!prepared(&views[i].v))goto reject;
#endif
    preset_rejected=0;
    preset_ready=id; /* final release publication; commit only in ISR */
    return 1;
reject:
#if PRESET_HAS_FX
    cancel_views();
#endif
    preset_hold=0;return 0;
}
static unsigned preset_block_begin(void)
{
    unsigned id=preset_ready;
    if(!id)return 0;
#if PRESET_HAS_FX
    {
        unsigned i;
        for(i=0;i<view_count;i++)if(views[i].touched&&views[i].v.mb->status==CP100FX_FX_FAULT)
            goto reject;
    }
#endif
#if !CP100FX_NAM_PROFILE
    if((preset_nam_mask&1u)&&preset_nam[0]&&cp100fx_nam_audio_status!=2)goto reject;
    /* NAM request setter is explicitly a bounded aligned-word store;
     * no loading, reset, libm or inference is performed here. */
    {
        unsigned i;
        for(i=0;i<3;i++)if(preset_nam_mask&(1u<<i))
            (void)cp100fx_dsp_nam.set_parameter(i,preset_nam[i]);
    }
#endif
    preset_hold=0;return id;
#if PRESET_HAS_FX || !CP100FX_NAM_PROFILE
reject:
    preset_rejected=id;preset_cancel=1;preset_ready=0;
    return 0; /* keep barrier raised; foreground rolls back */
#endif
}
static void preset_block_end(unsigned id)
{if(id){preset_applied=id;preset_ready=0;}}

void cp100fx_dsp_chain_init(void)
{
    unsigned int i;
    cp100fx_dsp_output_clips = cp100fx_dsp_output_invalid = 0u;
    preset_hold=preset_ready=preset_applied=preset_rejected=preset_cancel=0;
    for (i = 0u; modules[i]; ++i) {
        if (modules[i]->init() > 0) (void)modules[i]->reset();
    }
}

int cp100fx_dsp_set_parameter(unsigned int module, unsigned int parameter,
        unsigned int value)
{
    unsigned int i;
    if(cp100fx_dsp_preset_busy())return 0;
    for (i = 0u; modules[i]; ++i)
        if (modules[i]->id == module)
            return modules[i]->set_parameter(parameter, value);
    return 0;
}

static void service_effects(void)
{
#if !CP100FX_NAM_PROFILE
#if CP100FX_FX_GATE
    cp100fx_fx_gate_service();
#endif
#if CP100FX_FX_SLOTS
    cp100fx_fx_slots_service();
#endif
#if CP100FX_FX_HOST_EXTENDED
    cp100fx_fx_extended_service();
    cp100fx_fx_spatial_service();
#endif
#endif
}
void cp100fx_dsp_chain_service(void)
{
    if(preset_cancel){
#if PRESET_HAS_FX
        cancel_views();
#endif
        preset_cancel=0;preset_hold=0;
    }
    if(!cp100fx_dsp_preset_busy())service_effects();
}
unsigned cp100fx_fx_status(unsigned module)
{
    (void)module;
#if !CP100FX_NAM_PROFILE
#if CP100FX_FX_GATE
    if(module==CP100FX_DSP_MODULE_GATE)return cp100fx_fx_gate_status();
#endif
#if CP100FX_FX_SLOTS
    if(module==CP100FX_DSP_MODULE_FX_PRE||module==CP100FX_DSP_MODULE_FX_POST)
        return cp100fx_fx_slots_status(module);
#endif
#if CP100FX_FX_HOST_EXTENDED
    if(module==CP100FX_DSP_MODULE_SPATIAL)return cp100fx_fx_spatial_status();
    return cp100fx_fx_extended_status(module);
#endif
#endif
    return CP100FX_FX_OFF;
}
static int quantize(float sample)
{
    if (sample >= 8388607.0f) {
        if (sample > 8388607.0f) ++cp100fx_dsp_output_clips;
        return CP100FX_SAMPLE_MAX;
    }
    if (sample <= -8388608.0f) {
        if (sample < -8388608.0f) ++cp100fx_dsp_output_clips;
        return CP100FX_SAMPLE_MIN;
    }
    /* NaN fails both ordered comparisons. Never cast it to int. */
    if (!(sample >= -8388608.0f && sample <= 8388607.0f)) {
        ++cp100fx_dsp_output_invalid;
        return 0;
    }
    return (int)sample;
}

void cp100fx_dsp_chain_process(const int *rx_left, const int *rx_right,
        int *tx_left, int *tx_right, unsigned int frames)
{
    unsigned int i, needed = 0u, changed = 0u, committed=0u;
    cp100fx_dsp_block_t block;
    float gain;

    /* DMA always passes fixed-size distinct input/output arrays. Preserve
     * the legacy bounded integer path for no effects or unsupported size. */
    if(frames==CP100FX_AUDIO_BLOCK_FRAMES)committed=preset_block_begin();
    if (frames && frames <= CP100FX_AUDIO_BLOCK_FRAMES) {
        for (i = 0u; modules[i]; ++i)
            if (modules[i]->needs_process()) { needed = 1u; break; }
        if (needed) {
            for (i = 0u; i < frames; ++i) {
                left[i] = (float)rx_left[i] * (1.0f / 8388608.0f);
                right[i] = (float)rx_right[i] * (1.0f / 8388608.0f);
            }
            block.left = left;
            block.right = right;
            block.frames = frames;
            for (i = 0u; modules[i]; ++i) {
                if (modules[i]->needs_process() &&
                    modules[i]->process(&block) > 0) changed = 1u;
            }
        }
    }
    if (!changed) {
        cp100fx_process_block(rx_left, rx_right, tx_left, tx_right, frames);
        preset_block_end(committed);
        return;
    }
    /* Same wet scale as the proven listening path. Only one quantization
     * and master/expression gain, after all effects. */
    gain = (float)cp100fx_get_effective_volume() * (8388608.0f / 127.0f);
    for (i = 0u; i < frames; ++i) {
        tx_left[i] = quantize(left[i] * gain);
        tx_right[i] = quantize(right[i] * gain);
    }
    preset_block_end(committed);
}
