#ifndef FX_LIBRARY_PHASER_H
#define FX_LIBRARY_PHASER_H
#include "fx.h"
#include "kernels/legacy_phaser.h"
typedef struct {fx_switch sw;legacy_phaser_port channel[2];} fx_phaser;
void fx_phaser_init(fx_phaser *s);
void fx_phaser_reset(fx_phaser *s);
int fx_phaser_set(fx_phaser *s,unsigned parameter,unsigned value);
int fx_phaser_process(fx_phaser *s,fx_block b);

#endif
