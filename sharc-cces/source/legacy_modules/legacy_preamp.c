/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_preamp.h"
#include <string.h>


void legacy_preamp_tone(uint8_t low,uint8_t mid,uint8_t high,legacy_tone_args a[6])
{
    float l=low,m=mid,h=high;
    a[0]=(legacy_tone_args){l<64?l*(19.0f/63.0f)-12.0f:7.0f+(l-63.0f)*(2.0f/64.0f),78.0f,0.39f};
    a[1]=(legacy_tone_args){h<64?-h*(4.0f/63.0f):-4.0f-(h-63.0f)/64.0f,
                            h<64?602.0f:366.0f+(127.0f-h)*(236.0f/63.0f),0.71f};
    a[2]=(legacy_tone_args){h<64?h*(8.0f/63.0f)-2.0f:6.0f+(h-63.0f)*(2.0f/64.0f),1920.0f,0.3f};
    a[3]=(legacy_tone_args){h<64?h*(16.11f/63.0f):16.11f+(h-63.0f)*(9.764f/64.0f),6000.0f,0.3f};
    a[4]=(legacy_tone_args){m<64?0.0f:(m-63.0f)*(6.0f/64.0f),460.0f,0.49f};
    a[5]=(legacy_tone_args){m<64?m*(6.0f/63.0f)-6.0f:(m-63.0f)*(3.0f/64.0f),m<64?604.0f:800.0f,m<64?1.1f:0.44f};
}

void legacy_preamp_recalc(legacy_preamp_controls *c,unsigned pos)
{
    legacy_tone_args a[6];legacy_preamp_tone(c->low,c->mid,c->high,a);
    for(unsigned i=0;i<6;i++){
        if((pos==3&&i!=0)||(pos==4&&i<4)||(pos==5&&(i==0||i>3)))continue;
        c->band[i]=i==3?legacy_shelf(a[i].gain_db,a[i].hz,a[i].q,1):
                         legacy_peaking(a[i].gain_db,a[i].hz,a[i].q);
    }
}

int legacy_preamp_init(legacy_preamp_controls *c,uint8_t gain,uint8_t volume,
    uint8_t low,uint8_t mid,uint8_t high)
{
    if(gain>127||volume>127||low>127||mid>127||high>127)return 0;
    *c=(legacy_preamp_controls){0};c->gain=legacy_preamp_gain(gain);
    c->volume=legacy_ctrl_n(volume);c->low=low;c->mid=mid;c->high=high;
    legacy_preamp_recalc(c,0);return 1;
}

int legacy_preamp_set(legacy_preamp_controls *c,unsigned pos,uint8_t v)
{
    if(v>127)return 0;
    switch(pos){
    case 0:c->gain=legacy_preamp_gain(v);return 1;
    case 1:c->volume=legacy_ctrl_n(v);return 1;
    case 2:return 1; /* reserved, no store */
    case 3:c->low=v;break;
    case 4:c->mid=v;break;
    case 5:c->high=v;break;
    default:return 0;
    }
    legacy_preamp_recalc(c,pos);return 1;
}

float legacy_preamp_clip(float x)
{
    if(x>=0.21696999669075012f){
        float d=x-0.11999999731779099f;
        return 0.5400000214576721f*(d/(fabsf(d)+0.029999999329447746f))-0.19544099271297455f;
    }
    if(x<=-0.7117000222206116f){
        float d=-x-0.5299999713897705f;
        return -(0.800000011920929f*(d/(fabsf(d)+0.10000000149011612f))+0.19569000601768494f);
    }
    return x;
}

float legacy_preamp_process(legacy_preamp_state *s,const legacy_preamp_controls *c,float x)
{
    if(!c->enabled)return x;
    float y=legacy_df2_cascade(s->band,c->band,6,x*c->gain);
    s->monitor=legacy_preamp_clip(y)*c->volume;
    return s->monitor;
}

float legacy_preamp_gain(uint8_t v) { return 1.0f+5.0f*legacy_ctrl_n(v); }
