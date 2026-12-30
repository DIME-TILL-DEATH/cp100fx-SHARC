#ifndef FX_LIBRARY_FLANGER_H
#define FX_LIBRARY_FLANGER_H
#include "fx.h"
#include "kernels/legacy_flanger.h"
typedef struct {fx_switch sw;legacy_flanger_port channel[2];} fx_flanger;
typedef legacy_flanger_controls fx_flanger_controls;

/* Prepare a control-only copy outside audio; apply never resets history. */
void fx_flanger_get_controls(const fx_flanger *s, fx_flanger_controls *c);
int fx_flanger_prepare(fx_flanger_controls *c, unsigned parameter, unsigned value);
void fx_flanger_apply(fx_flanger *s, const fx_flanger_controls *c);

void fx_flanger_init(fx_flanger *s);
void fx_flanger_reset(fx_flanger *s);
int fx_flanger_set(fx_flanger *s,unsigned parameter,unsigned value);
int fx_flanger_process(fx_flanger *s,fx_block b);

/* True mono L implementation, no second plane or channel history.
 * Uses the same local parameter encoding and control preparation. */
typedef struct {fx_switch sw; legacy_flanger_port channel;} fx_flanger_mono;
void fx_flanger_mono_init(fx_flanger_mono *s);
void fx_flanger_mono_reset(fx_flanger_mono *s);
void fx_flanger_mono_get_controls(const fx_flanger_mono *s, fx_flanger_controls *c);
void fx_flanger_mono_apply(fx_flanger_mono *s, const fx_flanger_controls *c);
int fx_flanger_mono_set(fx_flanger_mono *s, unsigned parameter, unsigned value);
int fx_flanger_mono_process(fx_flanger_mono *s, float *left, unsigned frames);

#endif
