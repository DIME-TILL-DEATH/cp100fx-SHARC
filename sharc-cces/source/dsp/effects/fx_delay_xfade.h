#ifndef CP100FX_DELAY_XFADE_H
#define CP100FX_DELAY_XFADE_H
#include "kernels/legacy_delay.h"
/* Forward Delay uses a fixed physical ring. Time/offset changes crossfade
 * two read configurations, never interpolate the delay length. */
#define FX_DELAY_XFADE_TICKS 480u
typedef struct {unsigned period,offset;} fx_delay_head;
typedef struct {
    fx_delay_head from,to,queued;
    unsigned remaining;
} fx_delay_heads;
void fx_delay_heads_init(fx_delay_heads *s,unsigned period,unsigned offset);
void fx_delay_heads_request(fx_delay_heads *s,unsigned period,unsigned offset);
legacy_rv_pair fx_delay_heads_read(fx_delay_heads *s,const legacy_delay_state *d,float modulation);
#endif
