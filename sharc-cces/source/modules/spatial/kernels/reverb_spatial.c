/* Split from dev aab5389 legacy_reverb.c; arithmetic order retained. */
#include "reverb_network.h"
#include "legacy_dsp_utils.h"
#define R(off) legacy_rv_rd(s,(off))
#define W(off,val) legacy_rv_wr(s,(off),(val))
#define K(n) legacy_rv_k(n)
legacy_rv_pair legacy_rv_spatial_core(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,float x)
{
    static const int8_t wa[19]={64,-64,48,-64,48,64,-64,48,-64,48,64,-64,-64,48,49,44,-25,19,-25};
    static const int8_t wb[19]={64,-64,48,64,-64,48,-64,48,-64,64,48,-64,64,48,-64,-44,25,-32,19};
    static const int8_t pa[11]={64,-64,48,-64,48,-64,48,64,-64,48,0},pb[11]={64,-64,48,64,-64,48,-64,64,48,-64,48};
    const unsigned t=p->type;const float g=c->diffusion,T=c->time;
    float a=x+R(3)*K(t==2||t==6?86:t==5?80:73);W(2,a);
    int n=t==2?125:126;a=a*K(n)-R(3)*K(n)+R(4)*K(125);W(3,a);a*=2;
    for(unsigned i=0;i<3;i++)a=legacy_rv_ap(s,p,i,a,g);
    W(p->last,a);
#define INJ(i,n) legacy_rv_inj(s,p,(i),(n))
#define END(i) R(p->end[i])
#define PUT(i) W(p->begin[i],a)
#define AP(i) (a=legacy_rv_ap(s,p,(i),a,g))
#define MOD(i,j) do {a=legacy_rv_damp(s,c,(j),a);a=legacy_rv_modap(s,p,c,(i),a);} while(0)
    if(t==3){
        a=INJ(0,115)+END(12)*T;MOD(3,5);PUT(4);
        a=END(4)*T;AP(5);PUT(6);a=END(6)*T;AP(7);PUT(8);
        a=INJ(0,115)+END(6)*T;MOD(9,7);PUT(10);
    }else{
        int u=t==2?33:46,v=t==2?43:56,w=t==2?82:56;
        a=INJ(0,u)+INJ(1,v)+END(14)*T;MOD(3,5);PUT(4);
        a=INJ(2,56)+END(4)*T;AP(5);PUT(6);a=INJ(3,w)+END(6)*T;AP(7);PUT(8);
        a=INJ(4,u)+INJ(5,v)+END(8)*T;MOD(9,7);PUT(10);
    }
    a=END(10)*K(4)+R(10)*K(123);W(9,a);a*=K(-19);
    a+=END(10)*T+(t==3?0:INJ(6,56));
    AP(11);PUT(12);
    a=END(12)*T+(t==3?0:INJ(7,t==2?82:56));
    AP(13);PUT(14);
#undef INJ
#undef END
#undef PUT
#undef AP
#undef MOD
#undef R
#undef W
#undef K
    return (legacy_rv_pair){legacy_rv_sum(s,p->l,t==3?pa:wa,p->count),legacy_rv_sum(s,p->r,t==3?pb:wb,p->count)};
}

