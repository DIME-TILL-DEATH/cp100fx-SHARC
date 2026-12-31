#include "../../source/modules/tremolo/tremolo_saw.h"
#include "../../source/modules/tremolo/legacy_tremolo.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    float max_error=0.f,max_relative=0.f;
    unsigned long count=0u;
    for(unsigned wire=0u;wire<=127u;++wire){
        float m=legacy_tremolo_lfo_mod((fx_u8)wire).normalized;
        float exponent=m<.5f?1.f-1.5f*m:1.f-1.5f*(m-.5f);
        cp100fx_tremolo_saw_t s;
        cp100fx_tremolo_saw_prepare(&s,exponent);
        assert(cp100fx_tremolo_saw_eval(&s,0.f)==0.f);
        assert(cp100fx_tremolo_saw_eval(&s,1.f)==1.f);
        assert(cp100fx_tremolo_saw_eval(&s,0x1p-25f)==powf(0x1p-25f,exponent));
        for(unsigned k=1u;k<=24u;++k){
            for(unsigned j=0u;j<=4096u;++j){
                float x=ldexpf(1.f+(float)j/4096.f,-(int)k);
                float y=cp100fx_tremolo_saw_eval(&s,x),ref=powf(x,exponent);
                float err=fabsf(y-ref),relative=err/ref;
                assert(y>=0.f&&y<=1.f&&err<=1e-6f&&relative<=4e-6f);
                if(err>max_error)max_error=err;
                if(relative>max_relative)max_relative=relative;
                ++count;
            }
        }
        /* Exercise long-run target and smoothing parity at full depth,
         * both saw directions and a non-divisor phase increment. */
        float p=0.f,a=1.f,b=1.f;
        for(unsigned j=0u;j<30000u;++j){
            p+=.000301f;if(p>1.f)p=0.f;
            float x=m<.5f?1.f-p:p;
            a=legacy_tremolo_smooth(a,1.5f-1.5f*cp100fx_tremolo_saw_eval(&s,x));
            b=legacy_tremolo_smooth(b,1.5f-1.5f*powf(x,exponent));
            assert(fabsf(a-b)<=2e-6f);
        }
    }
    printf("Tremolo saw: %lu points, max abs %.9g, max rel %.9g, full-depth smoothing PASS\n",count,(double)max_error,(double)max_relative);
    return 0;
}
