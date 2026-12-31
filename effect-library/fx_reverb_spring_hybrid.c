#include "fx_reverb_spring_hybrid.h"
#define SPRING_HYBRID 1
#define SPRING_INSTANCE fx_reverb_spring_hybrid
#define SPRING_FN_(a,b) a##b
#define SPRING_FN_EXPAND(a,b) SPRING_FN_(a,b)
#define SPRING_FN(suffix) SPRING_FN_EXPAND(SPRING_INSTANCE,suffix)
#include "kernels/spring_module_impl.h"
