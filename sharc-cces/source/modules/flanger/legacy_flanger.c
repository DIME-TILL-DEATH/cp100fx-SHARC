/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_flanger.h"
#include <string.h>


float legacy_flanger_tick(legacy_flanger_state *s, float x,
    legacy_first_order_coeff hp, float step, float width, unsigned delay,
    float feedback, float dry, float wet, int sine, const float *table, int enabled)
{
    float in = legacy_first_order_tick(&s->hpf,hp,x);
    s->phase = legacy_mod_phase(s->phase,step);
    s->ring[s->cursor] = in + s->feedback_sample*feedback;
    unsigned index=(unsigned)(65535.0f*s->phase);
    float lfo = sine ? (table?table[index]:legacy_lfo_normalized(index)) : legacy_mod_triangle(s->phase);
    float offset = lfo*width;
    unsigned n = (unsigned)offset;
    float frac = offset-(float)n;
    unsigned i = (s->cursor+n+delay)&2047u;
    s->feedback_sample = s->ring[i]*(1.0f-frac)+s->ring[(i+1)&2047u]*frac;
    s->cursor = (s->cursor-1u)&2047u;
    float y = enabled ? x*dry+s->feedback_sample*wet*s->ramp : x;
    s->ramp = legacy_mod_ramp(s->ramp,enabled,0.01f,0.01f);
    return y;
}

int legacy_flanger_controls_set(legacy_flanger_controls *p,unsigned pos,fx_u8 v)
{
    if(v>127u)return 0;
    switch(pos){
    case 0:{legacy_crossfade_t g=legacy_mod_mix(v);p->dry=g.dry;p->wet=g.wet;break;}
    case 1:if(v>1)return 0;p->sine=v;break;
    case 2:p->step=legacy_flanger_step(v);break;
    case 3:p->width=legacy_flanger_width(v);break;
    case 4:p->delay=(unsigned)(8.062992095947266f*v);break;
    case 5:p->feedback=legacy_flanger_feedback(v);break;
    case 6:p->hp=legacy_first_order(legacy_mod_hpf_argument(v),1);break;
    default:return 0;
    }
    return 1;
}

int legacy_flanger_port_set(legacy_flanger_port *p,unsigned pos,fx_u8 v)
{
    return legacy_flanger_controls_set(&p->c,pos,v);
}

float legacy_flanger_port_tick(legacy_flanger_port *p,float x,const float *sine)
{
    return legacy_flanger_tick(&p->dsp,x,p->c.hp,p->c.step,p->c.width,p->c.delay,
                               p->c.feedback,p->c.dry,p->c.wet,p->c.sine,sine,p->c.enabled);
}

float legacy_flanger_step(fx_u8 v) { return 0.0002f*legacy_ctrl_volume(v); }

float legacy_flanger_width(fx_u8 v) { return 1023.0f*legacy_ctrl_volume(v); }

float legacy_flanger_feedback(fx_u8 v) { return 0.9f*legacy_ctrl_n(v); }

