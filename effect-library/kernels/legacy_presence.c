/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_presence.h"
#include <string.h>


int legacy_presence_set(legacy_presence_controls *c,uint8_t v)
{
    if(v>127)return 0;
    c->gain_db=(float)v*.244094491f;
    c->shelf=legacy_shelf(c->gain_db,6000.0f,.3f,1);return 1;
}

float legacy_presence_process(legacy_presence_state *s,const legacy_presence_controls *c,int selected,float x)
{return selected?legacy_df2_tick(&s->shelf,c->shelf,x):x;}
