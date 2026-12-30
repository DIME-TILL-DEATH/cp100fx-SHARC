/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_phaser.h"
#include <string.h>


unsigned legacy_phaser_stages(fx_u8 v) { return 4u+v; }

float legacy_phaser_coefficient(float phase, float width, float center)
{
    float t = 0.99f*(legacy_mod_triangle(phase)*width);
    return fmaxf(0.0f,fminf(0.99f,center-t*t));
}

float legacy_phaser_tick(legacy_phaser_state *s, float x,
    legacy_first_order_coeff hp, float step, float width, float center,
    unsigned stages, float feedback, float dry, float wet, int enabled)
{
    float in=legacy_first_order_tick(&s->hpf,hp,x);
    s->phase=legacy_mod_phase(s->phase,step);
    float a=legacy_phaser_coefficient(s->phase,width,center);
    float u=in+s->feedback_sample*feedback;
    for (unsigned i=0;i<stages;i++) {
        float y=s->stage[i]-a*u;
        s->stage[i]=u+a*y;
        u=y;
    }
    s->feedback_sample=u;
    float y=enabled?x*dry+u*wet*s->ramp:x;
    s->ramp=legacy_mod_ramp(s->ramp,enabled,0.01f,0.01f);
    return y;
}

int legacy_phaser_controls_set(legacy_phaser_controls *p,unsigned pos,fx_u8 v)
{
    if(v>127u)return 0;
    switch(pos){
    case 0:{legacy_crossfade_t g=legacy_mod_mix(v);p->dry=g.dry;p->wet=g.wet;break;}
    case 1:p->step=legacy_phaser_step(v);break;
    case 2:p->center=legacy_phaser_center(v);break;
    case 3:p->width=legacy_phaser_width(v);break;
    case 4:p->feedback=legacy_phaser_feedback(v);break;
    case 5:if(v>4)return 0;p->stages=legacy_phaser_stages(v);break;
    case 6:p->hp=legacy_first_order(legacy_mod_hpf_argument(v),1);break;
    default:return 0;
    }
    return 1;
}

int legacy_phaser_port_set(legacy_phaser_port *p,unsigned pos,fx_u8 v)
{
    return legacy_phaser_controls_set(&p->c,pos,v);
}

float legacy_phaser_port_tick(legacy_phaser_port *p,float x)
{
    return legacy_phaser_tick(&p->dsp,x,p->c.hp,p->c.step,p->c.width,p->c.center,p->c.stages,
                              p->c.feedback,p->c.dry,p->c.wet,p->c.enabled);
}

float legacy_phaser_step(fx_u8 v) { return 0.0001f*legacy_ctrl_volume(v); }

float legacy_phaser_center(fx_u8 v) { return 0.99f*powf((127.0f-v)/127.0f,0.1f); }

float legacy_phaser_width(fx_u8 v) { return legacy_ctrl_n(v); }

float legacy_phaser_feedback(fx_u8 v) { return 0.9f*sqrtf(legacy_ctrl_n(v)); }

