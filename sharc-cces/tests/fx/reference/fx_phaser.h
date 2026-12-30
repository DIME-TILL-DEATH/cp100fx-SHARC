#ifndef FX_LIBRARY_PHASER_H
#define FX_LIBRARY_PHASER_H
#include "fx.h"
#include "kernels/legacy_phaser.h"
typedef struct {fx_switch sw;legacy_phaser_port channel[2];} fx_phaser;
typedef legacy_phaser_controls fx_phaser_controls;

/* Prepare a control-only copy outside audio; apply never resets history. */
void fx_phaser_get_controls(const fx_phaser *s, fx_phaser_controls *c);
int fx_phaser_prepare(fx_phaser_controls *c, unsigned parameter, unsigned value);
void fx_phaser_apply(fx_phaser *s, const fx_phaser_controls *c);

void fx_phaser_init(fx_phaser *s);
void fx_phaser_reset(fx_phaser *s);
int fx_phaser_set(fx_phaser *s,unsigned parameter,unsigned value);
int fx_phaser_process(fx_phaser *s,fx_block b);

/* True mono L implementation, no second plane or channel history.
 * Uses the same local parameter encoding and control preparation. */
typedef struct {fx_switch sw; legacy_phaser_port channel;} fx_phaser_mono;
void fx_phaser_mono_init(fx_phaser_mono *s);
void fx_phaser_mono_reset(fx_phaser_mono *s);
void fx_phaser_mono_get_controls(const fx_phaser_mono *s, fx_phaser_controls *c);
void fx_phaser_mono_apply(fx_phaser_mono *s, const fx_phaser_controls *c);
int fx_phaser_mono_set(fx_phaser_mono *s, unsigned parameter, unsigned value);
int fx_phaser_mono_process(fx_phaser_mono *s, float *left, unsigned frames);

#endif
