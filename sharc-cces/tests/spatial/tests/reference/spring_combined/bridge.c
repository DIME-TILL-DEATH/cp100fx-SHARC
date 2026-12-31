#include "fx_reverb_spring.h"
#include <assert.h>
static fx_reverb_spring s;
void old_init(unsigned mode,const float *ir,unsigned n){
    fx_reverb_spring_init(&s);
    if(mode){assert(fx_reverb_spring_set_ir(&s,ir,n));assert(fx_reverb_spring_set(&s,FX_TYPE,1));}
}
void old_set(unsigned p,unsigned v){assert(fx_reverb_spring_set(&s,p,v));}
void old_process(float *l,float *r,unsigned n){assert(fx_reverb_spring_process(&s,(fx_block){l,r,n})>=0);}
