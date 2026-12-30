#ifndef FX_LIBRARY_TREMOLO_H
#define FX_LIBRARY_TREMOLO_H
#include "fx.h"
#include "kernels/legacy_tremolo.h"
typedef struct {fx_switch sw;legacy_tremolo_state state;unsigned rate;} fx_tremolo;
typedef struct {
    float step, depth;
    legacy_tremolo_modulation mod;
    fx_u16 time_ms;
    unsigned type, rate;
    int stereo;
} fx_tremolo_controls;

/* Prepare a control-only copy outside audio; apply never resets history. */
void fx_tremolo_get_controls(const fx_tremolo *s, fx_tremolo_controls *c);
int fx_tremolo_prepare(fx_tremolo_controls *c, unsigned parameter, unsigned value);
void fx_tremolo_apply(fx_tremolo *s, const fx_tremolo_controls *c);

void fx_tremolo_init(fx_tremolo *s);
void fx_tremolo_reset(fx_tremolo *s);
int fx_tremolo_set(fx_tremolo *s,unsigned parameter,unsigned value);
int fx_tremolo_process(fx_tremolo *s,fx_block b);

/* True mono L implementation, no second plane or channel history.
 * Uses the same local parameter encoding and control preparation. */
typedef struct {fx_switch sw; float phase, gain; fx_tremolo_controls c;} fx_tremolo_mono;
void fx_tremolo_mono_init(fx_tremolo_mono *s);
void fx_tremolo_mono_reset(fx_tremolo_mono *s);
void fx_tremolo_mono_get_controls(const fx_tremolo_mono *s, fx_tremolo_controls *c);
void fx_tremolo_mono_apply(fx_tremolo_mono *s, const fx_tremolo_controls *c);
int fx_tremolo_mono_set(fx_tremolo_mono *s, unsigned parameter, unsigned value);
int fx_tremolo_mono_process(fx_tremolo_mono *s, float *left, unsigned frames);

#endif
