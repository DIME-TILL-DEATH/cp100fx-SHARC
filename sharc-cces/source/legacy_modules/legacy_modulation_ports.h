#ifndef LEGACY_MODULATION_PORTS_H
#define LEGACY_MODULATION_PORTS_H
#include "legacy_modulation_er.h"
#include "legacy_remaining_controls.h"

/* Research ports for original mono FL/PH. Caller initializes state and
 * valid coefficients, supplies normalized 65536-float sine table for FL,
 * and decides whether and where the core is invoked (original ISR routes).
 * LED/PWM and preset-transition handlers are deliberately outside. */
typedef struct {
    legacy_flanger_state dsp;
    legacy_first_order_coeff hp;
    float step,width,feedback,dry,wet;
    unsigned delay;
    int sine,pre,enabled;
} legacy_flanger_port;
static inline int legacy_flanger_port_set(legacy_flanger_port *p,unsigned pos,uint8_t v)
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
    case 7:p->pre=v!=0;break;
    default:return 0;
    }
    return 1;
}
static inline float legacy_flanger_port_tick(legacy_flanger_port *p,float x,const float *sine)
{
    return legacy_flanger_tick(&p->dsp,x,p->hp,p->step,p->width,p->delay,
                               p->feedback,p->dry,p->wet,p->sine,sine,p->enabled);
}
typedef struct {
    legacy_phaser_state dsp;
    legacy_first_order_coeff hp;
    float step,width,center,feedback,dry,wet;
    unsigned stages;
    int pre,enabled;
} legacy_phaser_port;
static inline int legacy_phaser_port_set(legacy_phaser_port *p,unsigned pos,uint8_t v)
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
    case 7:p->pre=v!=0;break;
    default:return 0;
    }
    return 1;
}
static inline float legacy_phaser_port_tick(legacy_phaser_port *p,float x)
{
    return legacy_phaser_tick(&p->dsp,x,p->hp,p->step,p->width,p->center,p->stages,
                              p->feedback,p->dry,p->wet,p->enabled);
}
#endif
