/* Split from dev aab5389 legacy_reverb.c; arithmetic order retained. */
#include "reverb_network.h"
#include "legacy_dsp_utils.h"
#define R(off) legacy_rv_rd(s,(off))
#define W(off,val) legacy_rv_wr(s,(off),(val))
#define K(n) legacy_rv_k(n)
legacy_rv_pair legacy_rv_nonlinear_core(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,float x)
{
    static const fx_i8 wa[19]={64,-64,48,-64,48,64,-64,48,-64,48,64,-64,-64,48,49,44,-25,19,-25};
    static const fx_i8 wb[19]={64,-64,48,64,-64,48,-64,48,-64,64,48,-64,64,48,-64,-44,25,-32,19};
    const unsigned t=p->type;const float g=c->diffusion;
    float a=x+R(3)*K(t==2||t==6?86:t==5?80:73);W(2,a);
    int n=t==2?125:126;a=a*K(n)-R(3)*K(n)+R(4)*K(125);W(3,a);a*=2;
    for(unsigned i=0;i<3;i++)a=legacy_rv_ap(s,p,i,a,g);
    W(p->last,a);
#define INJ(i,n) legacy_rv_inj(s,p,(i),(n))
#define END(i) R(p->end[i])
#define PUT(i) W(p->begin[i],a)
#define AP(i) (a=legacy_rv_ap(s,p,(i),a,g))
#define MOD(i,j) do {a=legacy_rv_damp(s,c,(j),a);a=(p->type>4u&&c->phase==0.f)?legacy_rv_fixed_ap(s,p,c,(i),a):legacy_rv_modap(s,p,c,(i),a);} while(0)
    {
        int w[4]={64,38,25,38};if(t==6){w[0]=12;w[1]=25;w[2]=44;w[3]=64;}
        a=0;for(unsigned i=0;i<4;i++)a+=INJ(i,w[i]);MOD(3,5);PUT(4);
        a=END(4)*K(140);AP(5);PUT(6);a=END(6)*K(120);AP(7);PUT(8);
        a=0;for(unsigned i=0;i<4;i++)a+=INJ(i+4,w[i]);MOD(9,7);PUT(10);
    }
    a=END(10)*K(4)+R(10)*K(123);W(9,a);a*=K(-19);
    a+=END(10)*(t==6?1.504f:K(121));
    AP(11);PUT(12);
    a=END(12)*K(108)+END(12)*K(t==6?83:44);
    AP(13);PUT(14);
#undef INJ
#undef END
#undef PUT
#undef AP
#undef MOD
#undef R
#undef W
#undef K
    return legacy_rv_sum_pair(s,p->l,p->r,wa,wb,p->count);
}

