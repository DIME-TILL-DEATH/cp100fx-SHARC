#include "../dsp_fx.h"
#if CP100FX_FX_SLOTS
/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_compressor.h"
#include <string.h>
#include "legacy_dsp_utils.h"

float legacy_compressor_makeup(float threshold_db,float ratio_makeup,float output_db)
{
    float makeup_db=-threshold_db+threshold_db/ratio_makeup;
    return (expf(output_db*0.115129254f)*expf(makeup_db*0.115129254f))*0.007f;
}

void legacy_compressor_reset(legacy_compressor_state *s) { s->envelope_db=1e-25f; }

float legacy_compressor_sample(legacy_compressor_state *s,float x,
    float threshold_db,float slope,float attack,float release,float output_gain)
{
    const float eps=1e-25f;
    float db=logf(fabsf(x)+eps)*8.685889244f;
    float target=fmaxf(db-threshold_db,0.0f)+eps;
    float k=s->envelope_db>=target?release:attack;
    s->envelope_db=target+k*(s->envelope_db-target);
    float reduction=(s->envelope_db-eps)*(slope-1.0f);
    return x*(expf(reduction*0.115129254f)*output_gain);
}

int legacy_compressor_set(legacy_compressor_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:c->threshold_db=(float)(int)-(24.0f+sqrtf((float)v)*(36.0f/sqrtf(127.0f)));break;
    case 1:c->ratio_makeup=legacy_comp_makeup_ratio(v);c->slope=legacy_comp_slope(v);break;
    case 2:c->output_db=(float)(unsigned)(0x1.42850ap-3f*v);break;
    case 3:c->attack=legacy_comp_attack_coeff(v);break;
    case 4:c->release=legacy_comp_release_coeff(v);break;
    default:return 0;
    }
    if(c->ratio_makeup>0)c->output_gain=legacy_compressor_makeup(c->threshold_db,c->ratio_makeup,c->output_db);
    return 1;
}

int legacy_compressor_init(legacy_compressor_controls *c,const uint8_t wire[5])
{
    for(unsigned i=0;i<5;i++)if(wire[i]>127)return 0;
    *c=(legacy_compressor_controls){0};
    for(unsigned i=0;i<5;i++)legacy_compressor_set(c,i,wire[i]);
    return 1;
}

float legacy_compressor_process(legacy_compressor_state *s,const legacy_compressor_controls *c,float x,int enabled)
{
    if(!enabled)return x;
    return legacy_compressor_sample(s,x,c->threshold_db,c->slope,c->attack,c->release,c->output_gain);
}

float legacy_comp_makeup_ratio(uint8_t v)
{
    return 7.0f + (120.0f/127.0f)*(float)v;
}

float legacy_comp_slope(uint8_t v)
{
    return (127.0f-(float)v)/127.0f;
}

float legacy_comp_attack_coeff(uint8_t v)
{
    return expf(-1000.0f/(48000.0f*(0.5f+(17.0f/127.0f)*(float)v)));
}

float legacy_comp_release_coeff(uint8_t v)
{
    return expf(-1000.0f/(48000.0f*(100.0f+(1000.0f/127.0f)*(float)v)));
}

float legacy_comp_threshold_argument(uint8_t v) { return -(24.0f+36.0f*sqrtf(legacy_ctrl_n(v))); }

#else
typedef int legacy_compressor_disabled;
#endif
