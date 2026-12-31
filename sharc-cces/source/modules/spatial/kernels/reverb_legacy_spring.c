/* Split from dev aab5389 legacy_reverb.c; arithmetic order retained. */
#include "reverb_legacy_spring.h"
#include "legacy_dsp_utils.h"
void legacy_rv_spring_time(legacy_rv_spring_controls *c,unsigned v)
{
    const unsigned a[6]={21,19,20,17,16,13}, b[6]={71,75,76,83,87,95};
    c->spring[0]=(float)(127u-v)/16129.0f+1.0f/127.0f;
    for(unsigned i=0;i<6;i++) c->spring[i+1]=(float)(a[i]*v)/16129.0f+(float)b[i]/127.0f;
}

legacy_rv_pair legacy_rv_spring(legacy_rv_spring_state *s,const legacy_rv_spring_controls *c,float a)
{
#define R(off) s->ring[(s->cursor+(off))&(LEGACY_RV_SPRING_RING-1u)]
#define W(off,val) (s->ring[(s->cursor+(off))&(LEGACY_RV_SPRING_RING-1u)]=(val))
#define K(n) legacy_rv_k(n)
#define ADD(off,n) (a+=R(off)*K(n))
#define LOAD(off,n) (a=R(off)*K(n))
#define STORE_SCALE(off,n) do {W(off,a);a*=K(n);} while(0)
#define STORE_ADD(off,n) do {W(off,a);a+=a*K(n);} while(0)
    a*=10;STORE_SCALE(23470,44);ADD(23494,-7);ADD(23512,4);STORE_SCALE(25172,127);ADD(25166,91);W(25165,a);
    LOAD(23519,25);ADD(23664,18);ADD(24174,-108);W(24161,a);
    LOAD(23848,11);ADD(24040,6);ADD(24183,-108);W(24175,a);
    LOAD(23664,18);ADD(23848,11);ADD(24198,108);W(24191,a);
    LOAD(24040,6);ADD(24190,-108);W(24184,a);
    LOAD(25165,127);ADD(24174,25);ADD(24183,-25);ADD(24190,-25);ADD(24202,-25);STORE_SCALE(25168,127);ADD(25169,-127);ADD(24204,124);STORE_SCALE(24203,62);ADD(25161,-25);STORE_SCALE(25174,127);
    LOAD(25163,99);ADD(25565,16);W(25162,a);ADD(25565,55);W(25172,a);
    static const unsigned tap[6]={4323,8299,12098,15292,18097,20282},dst[6]={2,4324,8300,12099,15293,18098};
    for(unsigned i=0;i<6;i++){
        a=-R(tap[i])*(i<3?c->spring[0]:K(1));ADD(20284+3*i,104);STORE_ADD(20283+3*i,127);
        a-=R(tap[i])*c->spring[i+1];ADD(25172,32);W(dst[i],a);
    }
    a=R(2231)+R(5433)+R(10095)+R(13561)+R(15751)+R(18098);ADD(21239,-90);STORE_SCALE(20301,90);ADD(21239,127);ADD(21903,-90);STORE_SCALE(21240,90);ADD(21903,127);STORE_ADD(25172,127);float left=a;
    a=R(2237)+R(5253)+R(10243)+R(13347)+R(15704)+R(18165);ADD(22821,-90);STORE_SCALE(21904,90);ADD(22821,127);ADD(23469,-90);STORE_SCALE(22822,90);STORE_ADD(25172,127);
#undef ADD
#undef LOAD
#undef STORE_SCALE
#undef STORE_ADD
    return (legacy_rv_pair){left,a};
}


#undef R
#undef W
#undef K
