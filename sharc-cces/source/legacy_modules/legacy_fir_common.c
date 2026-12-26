/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_fir_common.h"
#include <string.h>


void legacy_fir_exchange24(legacy_fir_exchange_state *s,float ir_volume,
    const float cab_in[24],const float amp_in[24],
    const float primary_return[24],const float aux_return[24],const float amp_return[24],
    float cabinet_out[24],float amp_out[24])
{
    unsigned ca=s->cab_cursor,cb=s->amp_cursor;
    for(unsigned i=0;i<24;i++){
        s->auxiliary[ca]=s->primary[ca];
        s->primary[ca]=cab_in[i];
        s->amp[cb]=amp_in[i];
        cabinet_out[i]=((primary_return[i]+aux_return[i])*.5f)*ir_volume;
        amp_out[i]=amp_return[i];
        if(++ca==LEGACY_CAB_RING)ca=0;
        if(++cb==LEGACY_AMP_RING)cb=0;
    }
    s->cab_cursor=ca;s->amp_cursor=cb;
}
