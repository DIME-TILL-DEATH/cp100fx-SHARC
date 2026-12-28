#include "modules.h"
#include "wire.h"
#include "../audio/audio.h"

int master_read(unsigned int param, volatile unsigned int *p)
{
    if (param == WIRE_PARAMS) {
        p[MASTER_LEVEL_OFFSET] = cp100fx_get_master_volume();
        p[MASTER_EXPRESSION_OFFSET] = cp100fx_get_expression_volume();
    } else {
        *p = param == WIRE_EXPRESSION ? cp100fx_get_expression_volume()
                                      : cp100fx_get_master_volume();
    }
    return 1;
}

int master_write(unsigned int param, const volatile unsigned int *p)
{
    unsigned int level, expression;
    if (param == WIRE_PARAMS) {
        level = p[MASTER_LEVEL_OFFSET];
        expression = p[MASTER_EXPRESSION_OFFSET];
    } else {
        level = param == WIRE_LEVEL ? *p : cp100fx_get_master_volume();
        expression = param == WIRE_EXPRESSION ? *p : cp100fx_get_expression_volume();
    }
    if (level > CP100FX_VOLUME_MAX || expression > CP100FX_VOLUME_MAX) return 0;
    cp100fx_set_volumes(level, expression);
    return 1;
}
