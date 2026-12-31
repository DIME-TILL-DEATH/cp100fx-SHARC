#ifndef FX_REVERB_LEGACY_SPRING_KERNEL_H
#define FX_REVERB_LEGACY_SPRING_KERNEL_H
#include "reverb_common.h"
#define LEGACY_RV_SPRING_RING 32768u
typedef struct {float ring[LEGACY_RV_SPRING_RING]; unsigned cursor;} legacy_rv_spring_state;
typedef struct {float spring[7];} legacy_rv_spring_controls;
void legacy_rv_spring_time(legacy_rv_spring_controls *c,unsigned v);
legacy_rv_pair legacy_rv_spring(legacy_rv_spring_state *s,const legacy_rv_spring_controls *c,float a);
#endif
