#include "../source/legacy_modules/legacy_resonance_filter.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    static const uint32_t seed[]={0,1,2,3,7,0x7fffffff,0x80000000,0xffffffff,0x12345678};
    static const uint32_t first[][3]={{139003518,859374424,35076000},{335903614,436792849,452360226},{1817669548,40404659,637198745},{1151951833,1791500117,822037264},{636564622,205947357,1561391339},{162288314,1242665922,2113943982},{1644054248,846277732,151298853},{804721233,1255762614,1997721129},{1924875670,549697872,2124496946}};
    for(unsigned i=0;i<sizeof(seed)/sizeof(seed[0]);i++){
        uint64_t s=legacy_rand_seed(seed[i]);
        assert(s==(uint64_t)(uint32_t)(seed[i]-1u));
        for(unsigned j=0;j<3;j++)assert(legacy_rand_step(&s)==first[i][j]);
        assert(legacy_rf_original_random(seed[i],0)==first[i][0]);
    }
    puts("legacy RNG fixtures PASS");return 0;
}
