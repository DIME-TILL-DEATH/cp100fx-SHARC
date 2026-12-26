#include "legacy_eq_port.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    legacy_df2_state s={.1f,.11f};
    legacy_biquad c={.24f,.22f,.2f,.28f,.26f};
    float w=(.3f+.1f*.26f)+.11f*.28f;
    float y=(.1f*.2f+.11f*.22f)+w*.24f;
    CHECK(legacy_df2_tick(&s,c,.3f)==y);CHECK(s.w2==.11f&&s.w1==w);
    legacy_eq_controls eq;legacy_eq_init(&eq);
    for(unsigned b=0;b<5;b++){
        for(unsigned v=0;v<=30;v++)CHECK(legacy_eq_set(&eq,b,v));
        CHECK(legacy_eq_set(&eq,b,15));CHECK(legacy_eq_set_band(&eq,b,0));
        CHECK(legacy_eq_set_band(&eq,b+5,0));
        CHECK(!legacy_eq_set_band(&eq,b+5,128));
    }
    for(unsigned v=0;v<=127;v++){CHECK(legacy_eq_set(&eq,5,v));CHECK(legacy_eq_set(&eq,6,v));}
    CHECK(!legacy_eq_set(&eq,7,0));CHECK(!legacy_eq_set(&eq,0,31));
    for(unsigned pre=0;pre<=1;pre++)for(unsigned on=0;on<=1;on++){
        legacy_eq_state st={0};legacy_eq_init(&eq);eq.enabled=on;eq.pre=pre;
        for(unsigned i=0;i<5;i++)eq.band[i]=(legacy_biquad){.7f,.2f,.1f,.25f,-.12f};
        eq.hp=(legacy_first_order_coeff){.8f,-.8f,.6f};eq.lp=(legacy_first_order_coeff){.2f,.2f,.6f};
        float a=legacy_eq_pre(&st,&eq,.23f);
        CHECK((st.band[0].w1!=0)==(pre&&on));
        float out=legacy_eq_post(&st,&eq,.23f);
        CHECK((st.band[0].w1!=0)==(!pre||on));CHECK(st.hp.x1==.23f);
        CHECK(isfinite(a)&&isfinite(out));if(!on)CHECK(out==.23f&&a==.23f);
    }
    printf("legacy_eq_port PASS %u\n",checks);return 0;
}
