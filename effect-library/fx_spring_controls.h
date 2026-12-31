#ifndef FX_SPRING_CONTROLS_H
#define FX_SPRING_CONTROLS_H
#include "fx_tail.h"
#include "kernels/spring_types.h"
/* Same audition control indices as the original combined module.
 * Index 1 is Type in Hybrid; reserved in Parametric. Not a wire ABI. */
enum {FX_SPRING_MIX,FX_SPRING_TYPE,FX_SPRING_DECAY,FX_SPRING_DWELL,
      FX_SPRING_TONE,FX_SPRING_DRIP,FX_SPRING_TAIL_LEVEL,FX_SPRING_PARAMS};
typedef struct {float mix,dwell,tone,drip,tail;} fx_spring_controls;
typedef struct {const float *coeff;unsigned taps;} fx_spring_ir;
#endif
