#include "../source/legacy_modules/legacy_delay_core.h"
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <math.h>

static legacy_delay_state a,b;
static unsigned checks;
static void check(int ok){++checks;assert(ok);}
static void near(float x,double y){check(fabs((double)x-y)<2e-6);}
static legacy_delay_controls controls(uint32_t n,uint32_t offset)
{
    legacy_delay_controls c={0};
    c.period=n;c.second_offset=offset;c.feedback=.72f;c.input_gain=.35f;c.second_gain=.6f;
    c.pan1_a=.25f;c.pan1_b=.8f;c.pan2_a=.7f;c.pan2_b=.4f;
    c.hp=(legacy_first_order_coeff){.82f,-.82f,.64f};
    c.lp=(legacy_first_order_coeff){.17f,.17f,.66f};
    return c;
}
static void seed(legacy_delay_state *s,uint32_t w,uint32_t r)
{
    memset(s,0,sizeof *s);
    for(uint32_t i=0;i<LEGACY_DELAY_RING_WORDS;i++)
        s->ring[i]=(float)(sin(i*.071+1)*.4+cos(i*.023)*.13);
    s->forward=w;s->reverse=r;
    s->hp=(legacy_first_order_state){.12f,-.04f};
    s->lp=(legacy_first_order_state){-.19f,.09f};
}
static double interp(const legacy_delay_state *s,uint32_t n,uint32_t k,double f)
{
    return (1-f)*s->ring[k%n]+f*s->ring[(k+1)%n];
}
static void fixture(uint32_t n,uint32_t w,uint32_t r,uint32_t k,float frac,uint32_t off,
    int rev,int hp,int lp)
{
    legacy_delay_controls c=controls(n,off);
    c.reverse_mode=rev;c.hp_enabled=hp;c.lp_enabled=lp;
    seed(&a,w,r);b=a;
    double fwd=interp(&a,n,k,frac),rr=a.ring[r];
    double gap=fabs((double)w-r);
    if(gap<=128)rr*=gap/128;
    if(r<128)rr*=r/127.0;
    if(n>=128 && r>n-128)rr*=(n-r)/128.0;
    double first=rev?rr:fwd,second=(off==0||off==n)?0:interp(&a,n,k+off,frac);
    double high=c.hp.b0*first+c.hp.b1*a.hp.x1+c.hp.a1*a.hp.y1;
    double low=c.lp.b0*first+c.lp.b1*a.lp.x1+c.lp.a1*a.lp.y1;
    double series=c.lp.b0*(hp?high:first)+c.lp.b1*a.lp.x1+c.lp.a1*a.lp.y1;
    double oldfb=lp?low:hp?high:fwd,newfb=lp?series:hp?high:fwd;
    legacy_delay_result x=legacy_delay_core_tick_original(&a,&c,.37f,k,frac);
    legacy_delay_result y=legacy_delay_core_tick(&b,&c,.37f,k,frac);
    near(x.reverse_sample,rr);near(y.reverse_sample,rr);near(x.first,first);near(y.first,first);
    near(x.second,second);near(y.second,second);near(x.feedback_sample,oldfb);near(y.feedback_sample,newfb);
    near(x.a,first*c.pan1_a+second*c.pan2_a*c.second_gain);
    near(x.b,first*c.pan1_b+second*c.pan2_b*c.second_gain);near(y.a,x.a);near(y.b,x.b);
    near(a.ring[w],.37f*c.input_gain+oldfb*c.feedback);near(b.ring[w],.37f*c.input_gain+newfb*c.feedback);
    near(a.hp.y1,hp?high:-.04f);near(b.hp.y1,a.hp.y1);
    near(a.lp.y1,lp?low:.09f);near(b.lp.y1,lp?series:.09f);
    near(a.lp.x1,lp?first:-.19f);near(b.lp.x1,lp?(hp?high:first):-.19f);
    check(a.forward==(w+1>=n?0:w+1));check(b.forward==a.forward);
    check(a.reverse==(r==0?n-1:r-1));check(b.reverse==a.reverse);
    if(!(hp&&lp))check(memcmp(&a,&b,sizeof a)==0);
}
int main(void)
{
    for(unsigned i=0;i<128;i++){
        const double t=i/127.0;
        const float cutoff[2]={(float)(1000+19000*(1-t)*(1-t)),(float)(20+980*t*t)};
        for(int hp=0;hp<2;hp++){
            legacy_first_order_coeff f=legacy_delay_filter_coeff(cutoff[hp],hp);
            double w=6.283185307179586*cutoff[hp];
            double k=(hp?48000:w)/(48000+w);
            near(f.b0,k);near(f.b1,hp?-k:k);near(f.a1,(48000-w)/(48000+w));
        }
    }
    for(int rev=0;rev<2;rev++)for(int hp=0;hp<2;hp++)for(int lp=0;lp<2;lp++){
        fixture(240,10,8,238,.25f,60,rev,hp,lp);
        fixture(240,239,239,240,.75f,240,rev,hp,lp);
        fixture(24,0,0,23,.5f,0,rev,hp,lp);
        fixture(65520,65519,65499,65540,.9f,32000,rev,hp,lp);
        fixture(240,511,127,520,.1f,1,rev,hp,lp);
    }
    /* Concrete original instruction-window output vector, both filters on. */
    seed(&a,10,8);legacy_delay_controls c=controls(240,60);
    c.reverse_mode=c.hp_enabled=c.lp_enabled=1;b=a;
    legacy_delay_result old=legacy_delay_core_tick_original(&a,&c,.37f,238,.25f);
    legacy_delay_result fix=legacy_delay_core_tick(&b,&c,.37f,238,.25f);
    near(old.reverse_sample,.0005194921395741403);near(old.first,.0005194921395741403);
    near(old.second,-.334745854139328);near(old.feedback_sample,.027188319712877274);
    near(old.a,-.14046338200569153);near(old.b,-.07992342114448547);near(old.written,.14907559752464294);
    check(fabsf(fix.feedback_sample-old.feedback_sample)>.001f);
    /* Long impulse, no modulation: corrected cascade compared to independent
     * double reference with an equivalent 24-sample active ring.
     */
    memset(&a,0,sizeof a);memset(&b,0,sizeof b);c=controls(24,0);
    c.hp_enabled=c.lp_enabled=1;c.input_gain=1;c.feedback=.6f;
    c.hp=(legacy_first_order_coeff){.75f,-.75f,.5f};
    c.lp=(legacy_first_order_coeff){.25f,.25f,.5f};
    c.pan1_a=c.pan1_b=1;
    double ring[24]={0},hx=0,hy=0,lx=0,ly=0;
    float old_sum=0,new_sum=0;
    for(unsigned i=0;i<8192;i++){
        unsigned k=i%24;double z=ring[k];double h=.75*z-.75*hx+.5*hy;
        double l=.25*h+.25*lx+.5*ly;hx=z;hy=h;lx=h;ly=l;
        ring[k]=(i==0?1:0)+.6*l;
        fix=legacy_delay_core_tick(&a,&c,i==0?1:0,k,0);
        old=legacy_delay_core_tick_original(&b,&c,i==0?1:0,k,0);
        near(fix.a,z);near(fix.feedback_sample,l);near(fix.written,ring[k]);
        check(isfinite(fix.written));new_sum+=fix.a;old_sum+=old.a;
    }
    check(fabsf(new_sum-old_sum)>.5f);
    check(fabsf(new_sum-1.0f)<1e-4f); /* HPF removes DC from feedback */
    printf("PASS: %u checks, 40 Delay configurations and 8192-sample corrected impulse\n",checks);
    return 0;
}
