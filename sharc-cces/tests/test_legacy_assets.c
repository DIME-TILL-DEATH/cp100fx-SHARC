#include "legacy_amp_banks.h"
#include "legacy_dsp_utils.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static float active[LEGACY_AMP_TAPS];
static float lfo0[LEGACY_LFO_WORDS],lfo1[LEGACY_LFO_WORDS],lfo2[LEGACY_LFO_WORDS],bipolar[LEGACY_LFO_WORDS];
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do { assert(x); ++checks; } while(0)
    int flat=0;
    for(unsigned type=0;type<23;type++){
        float prior=active[0];
        CHECK(legacy_amp_select_builtin(active,type,&flat));
        CHECK(flat==(type==8));
        if(flat){CHECK(active[0]==prior);continue;}
        unsigned bank=type-(type>8);
        for(unsigned i=0;i<LEGACY_AMP_TAPS;i++)
            CHECK(active[i]==legacy_amp_banks[bank*LEGACY_AMP_TAPS+i]*((type==2||type==3)?1.5f:1.f));
    }
    CHECK(legacy_amp_banks[0]==1.f);
    CHECK(!memcmp(legacy_amp_banks+8*LEGACY_AMP_TAPS,legacy_amp_banks+14*LEGACY_AMP_TAPS,sizeof active));
    CHECK(!memcmp(legacy_amp_banks+13*LEGACY_AMP_TAPS,legacy_amp_banks+21*LEGACY_AMP_TAPS,sizeof active));
    legacy_make_lfo_tables(lfo0,lfo1,lfo2,bipolar);
    for(unsigned i=0;i<LEGACY_LFO_WORDS;i++){
        CHECK(lfo0[i]==.5f*(1.f+bipolar[i]));
        CHECK(lfo1[i]==lfo0[(i+21845u)&65535u]);
        CHECK(lfo2[i]==lfo0[(i+43690u)&65535u]);
    }
    CHECK(lfo0[0]==.5f&&bipolar[0]==0.f);
    printf("legacy ROM assets PASS %u\n",checks);return 0;
}
