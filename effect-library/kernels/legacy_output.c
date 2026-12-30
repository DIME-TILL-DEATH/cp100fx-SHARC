/* Research-only MONO reference. Function bodies preserved from the pinned
 * header-only reconstruction; see matching header and evidence docs. */
#include "legacy_output.h"
#include <string.h>


float legacy_output_clip(float x)
{
    float a=fabsf(x);
    if(a>0.9486f) { float d=a-0.91838997f; return copysignf(0.98f*(d/(fabsf(d)+0.001f)),x); }
    return x;
}
