#ifndef FX_LIBRARY_OUTPUT_H
#define FX_LIBRARY_OUTPUT_H
#include "fx.h"
#include "kernels/legacy_output.h"
typedef struct {fx_switch sw;unsigned reserved;} fx_output;
void fx_output_init(fx_output *s);
void fx_output_reset(fx_output *s);
int fx_output_set(fx_output *s,unsigned parameter,unsigned value);
int fx_output_process(fx_output *s,fx_block b);

#endif
