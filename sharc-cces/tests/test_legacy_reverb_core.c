#include "../source/legacy_modules/legacy_reverb_core.h"
#include "legacy/legacy_reverb_fixtures.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static legacy_rv_state s;
static float expected[LEGACY_RV_RING];
static unsigned checks;
static double max_sample, max_state, max_seq;
static void check(int ok){++checks;assert(ok);}
static void near(double a,double b,double tol,double *max)
{ double e=fabs(a-b);if(e>*max)*max=e;if(!(e<tol))fprintf(stderr,"mismatch %.12g %.12g err %.12g tol %.12g\n",a,b,e,tol);check(e<tol); }
static legacy_rv_controls controls(float scale)
{
    legacy_rv_controls c={.55f,.4f,.65f,.35f,.31f,255*scale,{0}};
    legacy_rv_spring_time(&c,19);return c;
}
static void phase_tick(legacy_rv_controls *c,float step)
{ c->phase+=step;if(c->phase>2)c->phase=0; }
static uint32_t hash_word(uint32_t h,uint32_t x){return (h^x)*16777619u;}
static void layout_sweep(void)
{
    static const uint32_t hash[6]={0x9c821f66u,0xb7f51284u,0xf0fcb059u,0,0xe3d07f7du,0x4cfc1a0du};
    for(unsigned t=1;t<=6;t++)if(t!=4){
        uint32_t h=2166136261u;
        for(unsigned v=0;v<128;v++){
            double x=(double)v/127;float scale=(float)(.3+5.7*(x*x));legacy_rv_layout p;
            check(legacy_rv_setup(&p,t,scale));uint32_t m[96];for(unsigned i=0;i<96;i++)m[i]=0xdeadbeefu;
            for(unsigned i=0;i<15;i++){m[i]=p.end[i]-p.begin[i];m[64+2*i]=p.end[i];m[65+2*i]=p.end[i]+1;}
            for(unsigned i=0;i<p.count;i++){m[16+i]=p.l[i];m[36+i]=p.r[i];}
            for(unsigned i=0;i<(t==3?1u:8u);i++)m[56+i]=p.shift[i];
            m[94]=p.mod[0];m[95]=p.mod[1];for(unsigned i=0;i<96;i++)h=hash_word(h,m[i]);
        }
        if(h!=hash[t-1])fprintf(stderr,"layout type%u %08x expected %08x\n",t,h,hash[t-1]);
        check(h==hash[t-1]);
    }
}
static void single_fixture(unsigned t)
{
    legacy_rv_layout p;check(legacy_rv_setup(&p,t,1));legacy_rv_controls c=controls(1);
    s.cursor=196000;for(unsigned i=0;i<LEGACY_RV_RING;i++)s.ring[i]=expected[i]=(float)(sin(i*.071+1)*.4);
    const legacy_rv_fixture *f=&legacy_rv_fixtures[t-1];
    for(unsigned i=0;i<f->count;i++)expected[(s.cursor+f->cell[i].offset)%LEGACY_RV_RING]=f->cell[i].value;
    legacy_rv_pair y=legacy_rv_core(&s,&p,&c,.12f);
    near(y.a,f->a,2e-6,&max_sample);near(y.b,f->b,2e-6,&max_sample);check(s.cursor==196000);
    for(unsigned i=0;i<LEGACY_RV_RING;i++)near(s.ring[i],expected[i],2e-6,&max_state);
}
/* Original sequential-window aggregate and endpoint fixtures from
 * verify_reverb_sequence.mjs, 1024 ticks each. */
static const double seq[6][8]={
    {.8551179195055738,-.368370998185128,29.49911738057075,14.058463867090717,6.058676914253738,972.223864331045,-.02473602071404457,.03965963423252106},
    {1.416571311186999,-.5262532182969153,9.394609175415136,6.080807397093194,6.293590584071353,977.167403764515,-.09403415769338608,-.0632053092122078},
    {1.1345190037973225,-.24002751405350864,16.388645725385782,19.433559886341207,5.7833468272147,970.8613105867079,.143812358379364,.04171504080295563},
    {.5180228985846043,1.4721731897907375,22.633178084268707,49.87350595534464,15.959413633216172,1100.618673348823,-.1812504529953003,.05509897321462631},
    {.11566282412968576,.5054926897864789,16.1615588294387,9.55384485576313,5.7142933963332325,987.7805770039979,-.11079604923725128,.006922198459506035},
    {.17811988294124603,.4424198968335986,18.07945437553625,12.586203355037565,4.039395255895215,999.2423102837031,-.0938807800412178,-.055010613054037094}
};
static void sequence(unsigned t)
{
    legacy_rv_layout p;check(legacy_rv_setup(&p,t,.3f));legacy_rv_controls c=controls(.3f);c.phase=1.99f;
    s.cursor=5;for(unsigned i=0;i<LEGACY_RV_RING;i++)s.ring[i]=((int)(i*17u%251u)-125)/1024.0f;
    double a[8]={0};legacy_rv_pair y={0};
    for(unsigned i=0;i<1024;i++){
        y=legacy_rv_core(&s,&p,&c,((int)(i%37)-18)/512.0f);
        a[0]+=y.a;a[1]+=y.b;a[2]+=(double)y.a*y.a;a[3]+=(double)y.b*y.b;
        legacy_rv_advance(&s);phase_tick(&c,.001f);
    }
    for(unsigned i=0;i<LEGACY_RV_RING;i++){a[4]+=s.ring[i];a[5]+=(double)s.ring[i]*s.ring[i];}
    a[6]=y.a;a[7]=y.b;
    for(unsigned i=0;i<8;i++)near(a[i],seq[t-1][i],i<6?3e-4:2e-6,&max_seq);
}
static void impulse(unsigned t,float scale)
{
    legacy_rv_layout p;check(legacy_rv_setup(&p,t,scale));legacy_rv_controls c=controls(scale);
    memset(&s,0,sizeof s);double energy=0,tail=0;float peak=0;
    for(unsigned i=0;i<2*LEGACY_RV_RING;i++){
        legacy_rv_pair y=legacy_rv_core(&s,&p,&c,i==0?.12f:0);
        check(isfinite(y.a)&&isfinite(y.b));peak=fmaxf(peak,fmaxf(fabsf(y.a),fabsf(y.b)));
        double e=(double)y.a*y.a+(double)y.b*y.b;energy+=e;if(i>=LEGACY_RV_RING)tail+=e;
        legacy_rv_advance(&s);phase_tick(&c,.000031f);
    }
    check(s.cursor==0);check(energy>0&&energy<100);check(peak<10);
    for(unsigned i=0;i<LEGACY_RV_RING;i++)check(isfinite(s.ring[i]));
    printf("mode%u size%.1f impulse peak %.8g energy %.8g second-wrap %.8g\n",t,scale,peak,energy,tail);
}
int main(void)
{
    layout_sweep();for(unsigned t=1;t<=6;t++){single_fixture(t);sequence(t);impulse(t,.3f);impulse(t,1);impulse(t,6);}
    printf("PASS %u checks, max fixture out %.9g state %.9g, sequence aggregate %.9g\n",checks,max_sample,max_state,max_seq);return 0;
}
