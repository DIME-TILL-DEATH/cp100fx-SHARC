#ifndef CP100FX_SPRING_TEST_BANKS_H
#define CP100FX_SPRING_TEST_BANKS_H
/* Test/qualification assets only. Include in the owning harness TU,
 * not in the module kernel. Caller initializes the instance, binds
 * while fully idle, and decides placement and gain. */
#include "fx_reverb_spring_hybrid.h"
#include "fisher_k10.h"
#include "roland_re301.h"
static inline int spring_test_bind_banks(fx_reverb_spring_hybrid *s)
{
    if(fx_reverb_spring_hybrid_active(s))return 0;
    return fx_reverb_spring_hybrid_bind_ir(s,FX_SPRING_TANK,
               fisher_k10_ir,FISHER_K10_IR_TAPS)
        && fx_reverb_spring_hybrid_bind_ir(s,FX_SPRING_ECHO,
               roland_re301_ir,ROLAND_RE301_IR_TAPS);
}
#endif
