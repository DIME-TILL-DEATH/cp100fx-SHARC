/* Only the physical word map and ASM execution are simulated. */
#include <assert.h>
#include <stdint.h>
static unsigned long ram[0xe8000];
#define NAM_DM_AT(address) (ram + (address))
#define dm
#include "../../source/modules/nam/pipeline/nam_pipeline_loader.c"
#define CP100FX_NAM_MODE1_READ() 0u
#include "../../source/modules/nam/nam.c"

const float *NAM_IN;
float *NAM_OUT;
unsigned long NAM_N[2];
void nam_reset_c(void) { assert(0 && "no raw reset allowed during transfer"); }
void nam_process_c(void)
{
    unsigned int i;
    assert(NAM_N[0] == 32 && ram[MODEL + 11 + 5] == 6);
    for (i = 0; i < 32; ++i) NAM_OUT[i] = NAM_IN[i] * 0.5f;
}
unsigned int test_hot_weight(void) { return ram[ram[MODEL+3]]; }
