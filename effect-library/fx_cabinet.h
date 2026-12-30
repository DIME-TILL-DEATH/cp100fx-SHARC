#ifndef FX_LIBRARY_CABINET_H
#define FX_LIBRARY_CABINET_H
#include "fx.h"
#include "kernels/legacy_cabinet.h"
#define FX_CABINET_TAPS 8192u
/* Independent instance. Stage and commit are serialized by caller.
 * Two coefficient banks, one continuously maintained stereo history. */
typedef struct {
    fx_switch sw;
    float taps[2][FX_CABINET_TAPS],history[2][FX_CABINET_TAPS];
    unsigned count[2],cursor,active,previous,remaining,staged;
    float volume,target_volume;
} fx_cabinet;
void fx_cabinet_init(fx_cabinet *s);
void fx_cabinet_reset(fx_cabinet *s);
int fx_cabinet_set(fx_cabinet *s,unsigned parameter,unsigned value);
int fx_cabinet_stage(fx_cabinet *s,const float *taps,unsigned count);
int fx_cabinet_commit(fx_cabinet *s);
int fx_cabinet_process(fx_cabinet *s,fx_block b);
#endif
