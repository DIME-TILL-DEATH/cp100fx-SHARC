/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_cabinet.h"
#include <string.h>
#include "legacy_dsp_utils.h"

int legacy_cab_set(legacy_cab_controls *c,unsigned pos,uint8_t v)
{
    if(v>127||pos>5)return 0;
    if(pos==0)c->volume=legacy_ctrl_volume(v); /* other MONO positions no-op */
    return 1;
}

float legacy_cab_route(legacy_fir_latches *s,const legacy_cab_controls *c,float x,float cab_return)
{
    if(!c->enabled)return x; /* original input latch holds */
    s->cab_input=x;
    return c->wet?cab_return:x; /* feed history even with dry output */
}

float legacy_ir_pcm24(uint32_t wire)
{
    uint32_t u=wire>>8;
    int32_t n=(int32_t)u;
    if(u&0x800000u)n-=0x1000000;
    return (float)n*1.1899999918796311e-7f;
}

float legacy_ir_direct_tick(float *history,unsigned *cursor,const float *taps,unsigned n,float x)
{
    unsigned w=*cursor,j=w;history[w]=x;float y=0;
    for(unsigned i=0;i<n;i++){y+=taps[i]*history[j];j=j?j-1:n-1;}
    if(++w==n)w=0;
    *cursor=w;return y;
}
