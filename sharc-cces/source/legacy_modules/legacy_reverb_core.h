#ifndef LEGACY_REVERB_CORE_H
#define LEGACY_REVERB_CORE_H
#include <stdint.h>
#include <math.h>

/* Research-only MONO types 1..6. Explicit controls; no outer bypass,
 * predelay, phase advance, mode reset or production integration. */
#define LEGACY_RV_RING 196608u
typedef struct { float ring[LEGACY_RV_RING]; uint32_t cursor; } legacy_rv_state;
typedef struct { unsigned type, count, begin[15], end[15], last, l[19], r[19], shift[8], mod[2]; } legacy_rv_layout;
typedef struct { float time, diffusion, damp1, damp2, phase, width, spring[7]; } legacy_rv_controls;
typedef struct { float a,b; } legacy_rv_pair;
static inline float legacy_rv_k(int n) { return (float)n/127.0f; }
static inline void legacy_rv_spring_time(legacy_rv_controls *c,unsigned v)
{
    const unsigned a[6]={21,19,20,17,16,13}, b[6]={71,75,76,83,87,95};
    c->spring[0]=(float)(127u-v)/16129.0f+1.0f/127.0f;
    for(unsigned i=0;i<6;i++) c->spring[i+1]=(float)(a[i]*v)/16129.0f+(float)b[i]/127.0f;
}
/* Caller supplies valid type1..6 and size factor .3..6; type4 ignores size.
 * Tables are exact initialized MONO DM words, not U2 memory geometry. */
static inline int legacy_rv_setup(legacy_rv_layout *p,unsigned type,float scale)
{
    static const unsigned plan_h[15]={214,342,105,644,4715,1246,3449,2360,2326,711,3976,1256,3429,1571,2442};
    static const unsigned plan_r[15]={191,304,93,573,4191,1107,3057,2098,2068,632,3534,1116,3048,1397,2171};
    static const unsigned lh[15]={1807,3803,5882,7444,9423,11159,13095,14882,17276,18738,20469,26293,22163,24705,28323};
    static const unsigned rh[15]={1046,2948,4901,6462,8393,10361,12074,14128,16273,17938,19526,21313,24961,23508,27336};
    static const unsigned lr[19]={1609,3384,5232,6619,8379,9913,11634,13222,15351,16651,18189,23366,19694,21954,25171,27408,32085,28053,29687};
    static const unsigned rr[19]={932,2623,4359,5747,7462,9212,10726,12552,14459,15939,17352,18940,22360,20890,24294,27634,32608,28658,31258};
    static const unsigned lp[11]={1807,3803,5882,7444,9423,17276,18738,20469,22163,24705,28323};
    static const unsigned rp[11]={1046,2948,4901,6462,8393,10361,16273,17938,19526,21313,23508};
    static const unsigned shifts[6][8]={{1000,3324,1338,2153,1124,3933,1635,2907},{1900,3999,2245,3079,2026,4900,2550,3850},{1953},{0},{290,2277,4277,6900,302,2077,4077,6400},{29,2277,4277,6900,402,1277,3277,6000}};
    if(type<1||type>6||!(scale>=0.3f&&scale<=6.0f)) return 0;
    *p=(legacy_rv_layout){0};p->type=type;if(type==4)return 1;
    const unsigned *plan=type==1||type==3?plan_h:plan_r;
    const unsigned *l=type==1?lh:type==3?lp:lr, *r=type==1?rh:type==3?rp:rr;
    p->count=type==2?19:type==3?11:15;
    unsigned next=13;
    for(unsigned i=0;i<15;i++){p->begin[i]=next;p->end[i]=next+(unsigned)(plan[i]*scale);next=p->end[i]+1;}
    p->last=next;
    for(unsigned i=0;i<p->count;i++){p->l[i]=(unsigned)(l[i]*scale);p->r[i]=(unsigned)(r[i]*scale);}
    for(unsigned i=0;i<8;i++)p->shift[i]=(unsigned)(shifts[type-1][i]*scale);
    p->mod[0]=(unsigned)((type==2?159:195)*scale);p->mod[1]=(unsigned)((type==2?189:228)*scale);
    return 1;
}
static inline unsigned legacy_rv_index(const legacy_rv_state *s,unsigned off)
{ return (s->cursor+off)%LEGACY_RV_RING; }
static inline float legacy_rv_rd(const legacy_rv_state *s,unsigned off)
{ return s->ring[legacy_rv_index(s,off)]; }
static inline void legacy_rv_wr(legacy_rv_state *s,unsigned off,float a)
{ s->ring[legacy_rv_index(s,off)]=a; }
static inline float legacy_rv_ap(legacy_rv_state *s,const legacy_rv_layout *p,unsigned i,float a,float g)
{ a-=g*legacy_rv_rd(s,p->end[i]);legacy_rv_wr(s,p->begin[i],a);return a*g+legacy_rv_rd(s,p->end[i]); }
static inline float legacy_rv_damp(legacy_rv_state *s,const legacy_rv_controls *c,unsigned i,float a)
{ legacy_rv_wr(s,i,a);a=a*c->damp1+legacy_rv_rd(s,i+1)*c->damp2;legacy_rv_wr(s,i,a);return a; }
static inline float legacy_rv_modap(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,unsigned i,float a)
{
    float f=(c->phase>1?2-c->phase:c->phase)*(p->type>4?0:c->width);
    unsigned j=(unsigned)f, off=p->begin[i]+p->mod[i==3?0:1]+j;f-=j;
    float y=legacy_rv_rd(s,off)*(1-f)+legacy_rv_rd(s,off+1)*f;
    legacy_rv_wr(s,11,y);a-=c->diffusion*y;legacy_rv_wr(s,p->begin[i],a);
    return a*c->diffusion+legacy_rv_rd(s,11);
}
static inline float legacy_rv_inj(const legacy_rv_state *s,const legacy_rv_layout *p,unsigned i,int n)
{ return legacy_rv_rd(s,p->last+p->shift[i])*legacy_rv_k(n); }
static inline float legacy_rv_sum(const legacy_rv_state *s,const unsigned *t,const int8_t *w,unsigned n)
{ float a=0;for(unsigned i=0;i<n;i++)if(w[i])a+=legacy_rv_rd(s,t[i])*legacy_rv_k(w[i]);return a; }

/* Fixed-offset Spring accumulator network. Write precedes scaling. */
static inline legacy_rv_pair legacy_rv_spring(legacy_rv_state *s,const legacy_rv_controls *c,float a)
{
#define R(off) legacy_rv_rd(s,(off))
#define W(off,val) legacy_rv_wr(s,(off),(val))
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
/* Core does NOT advance cursor or phase (original mode windows do not).
 * Controls phase in [0,2], width nonnegative, finite valid coefficients. */
static inline legacy_rv_pair legacy_rv_core(legacy_rv_state *s,const legacy_rv_layout *p,const legacy_rv_controls *c,float x)
{
    static const int8_t wa[19]={64,-64,48,-64,48,64,-64,48,-64,48,64,-64,-64,48,49,44,-25,19,-25};
    static const int8_t wb[19]={64,-64,48,64,-64,48,-64,48,-64,64,48,-64,64,48,-64,-44,25,-32,19};
    static const int8_t pa[11]={64,-64,48,-64,48,-64,48,64,-64,48,0},pb[11]={64,-64,48,64,-64,48,-64,64,48,-64,48};
    if(p->type==4)return legacy_rv_spring(s,c,x);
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
    if(t>4){
        int w[4]={64,38,25,38};if(t==6){w[0]=12;w[1]=25;w[2]=44;w[3]=64;}
        a=0;for(unsigned i=0;i<4;i++)a+=INJ(i,w[i]);MOD(3,5);PUT(4);
        a=END(4)*K(140);AP(5);PUT(6);a=END(6)*K(120);AP(7);PUT(8);
        a=0;for(unsigned i=0;i<4;i++)a+=INJ(i+4,w[i]);MOD(9,7);PUT(10);
    }else if(t==3){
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
    if(t>4)a+=END(10)*(t==6?1.504f:K(121));else a+=END(10)*T+(t==3?0:INJ(6,56));
    AP(11);PUT(12);
    if(t>4)a=END(12)*K(108)+END(12)*K(t==6?83:44);else a=END(12)*T+(t==3?0:INJ(7,t==2?82:56));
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
static inline void legacy_rv_advance(legacy_rv_state *s)
{ s->cursor=s->cursor?s->cursor-1u:LEGACY_RV_RING-1u; }
#endif
