#ifndef FX_LIBRARY_REVERB_RESIZE_H
#define FX_LIBRARY_REVERB_RESIZE_H
#include "fx.h"
/* Caller serializes setters/service and process; service clears history only
 * after process acknowledges the fully muted wet path. No second Size voice. */
enum {FX_RV_RESIZE_IDLE,FX_RV_RESIZE_FADING,FX_RV_RESIZE_READY,FX_RV_RESIZE_RECOVER};
typedef struct {unsigned phase,pending,remaining;float dry;} fx_reverb_resize;
static inline int fx_reverb_resize_pending(const fx_reverb_resize *s)
{return s->phase==FX_RV_RESIZE_FADING||s->phase==FX_RV_RESIZE_READY;}
static inline void fx_reverb_resize_begin(fx_reverb_resize *s,unsigned size,float dry)
{*s=(fx_reverb_resize){FX_RV_RESIZE_FADING,size,FX_FADE_FRAMES,dry};}
static inline float fx_reverb_resize_tick(fx_reverb_resize *s)
{
    if(!--s->remaining)s->phase=FX_RV_RESIZE_READY;
    return (float)s->remaining*(1.f/FX_FADE_FRAMES);
}
#endif
