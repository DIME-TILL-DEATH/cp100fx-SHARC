#include "../source/legacy_modules/legacy_reverb_default.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static legacy_rvd_state s;
static float expected[LEGACY_RVD_WORDS];
static unsigned checks;
static double max_out,max_mem,max_seq;
static void check(int ok){++checks;assert(ok);}
static void near(double a,double b,double tol,double *max)
{ double e=fabs(a-b);if(e>*max)*max=e;if(!(e<tol))fprintf(stderr,"mismatch %.12g %.12g err %.12g tol %.12g\n",a,b,e,tol);check(e<tol); }
static legacy_rvd_controls init(int flag)
{
    legacy_rvd_controls c={0};memset(&s,0,sizeof s);
    c.alternate=flag;c.damping=.3f;c.phase_step=.000031f;
    for(unsigned i=0;i<16;i++){c.gain[i]=(float)(.24+i*.01);s.history[i]=(float)(.03-i*.004);c.comb_len[i]=100+i*9;s.comb_pos[i]=i%2?c.comb_len[i]-1:13+i;}
    for(unsigned i=0;i<8;i++){c.ap_len[i]=25+i*5;s.ap_pos[i]=i%2?c.ap_len[i]-1:7+i;}
    check(legacy_rvd_valid(&c));return c;
}
/* Final touched cells from actual restricted original window, flag0/1. */
static const unsigned offsets[24]={13,28886,57571,86460,115129,144034,172687,201608,460455,470387,480277,490217,230245,259182,287803,316756,345361,374330,402919,431904,500099,510047,519921,529877};
static const float values[2][24]={
    {.05237641558f,-.04209354892f,-.08377997577f,.04882009700f,.03707060590f,-.09783065319f,-.02969273925f,.05703092739f,.5774050951f,-.08175756037f,.2469349504f,.03394886851f,.3064847589f,.2979802191f,.4257594645f,.3407223225f,.2403632700f,.3944057822f,.4222739339f,.2400872111f,.01065382361f,.1254032850f,-.1819646060f,.2472638786f},
    {-.2735106349f,.1088816822f,.2587532997f,-.2480710745f,-.2032453269f,.2630675137f,.02141561359f,-.2646773458f,.5774050951f,-.08175756037f,.2469349504f,.03394886851f,.4683019519f,.4855221510f,.1008241028f,.3460870683f,.6202184558f,.1918953359f,.1180901080f,.5866105556f,.01065382361f,.1254032850f,-.1819646060f,.2472638786f}
};
static const float hist[2][16]={
    {.07207491994f,-.02239504457f,-.06408146769f,.06851860136f,.05676911026f,-.07813214511f,-.00999423582f,.07672943175f,-.03982841223f,-.04833296314f,.07944628596f,-.005590862595f,-.1059499085f,.04809259996f,.07596077025f,-.1062259749f},
    {-.2538121343f,.1285801828f,.2784518003f,-.2283725739f,-.1835468262f,.2827660143f,.04111411795f,-.2449788302f,.1219887882f,.1392089725f,-.2454890758f,-.0002261078916f,.2739052773f,-.1544178426f,-.2282230705f,.2402973622f}
};
static void fixture(int flag)
{
    legacy_rvd_controls c=init(flag);s.cursor=42;s.phase=.31f;
    for(unsigned i=0;i<LEGACY_RVD_WORDS;i++)s.ring[i]=expected[i]=(float)(sin(i*.071+1)*.4);
    for(unsigned i=0;i<256;i++)s.short_ring[i]=(float)(sin(i*.07+1)*.4);
    for(unsigned i=0;i<24;i++)expected[offsets[i]]=values[flag][i];
    legacy_rv_pair y=legacy_rvd_tick(&s,&c,.12f);
    near(y.a,-.28205984830856323,2e-6,&max_out);near(y.b,-.5700047016143799,2e-6,&max_out);
    for(unsigned i=0;i<LEGACY_RVD_WORDS;i++)near(s.ring[i],expected[i],2e-6,&max_mem);
    for(unsigned i=0;i<16;i++){near(s.history[i],hist[flag][i],2e-6,&max_mem);check(s.comb_pos[i]==(i%2?0:14+i));}
    for(unsigned i=0;i<8;i++)check(s.ap_pos[i]==(i%2?0:8+i));
    for(unsigned i=0;i<256;i++)near(s.short_ring[i],i==42?.12f:(float)(sin(i*.07+1)*.4),2e-6,&max_mem);
    check(s.cursor==41);near(s.phase,.310030996799469,1e-7,&max_mem);
}
static const double seq[2][8]={
    {-2.5903361067175865,17.47109229164198,3.913528202503556,27.455163273542468,-71.34581563391839,2718.2129575747244,-.06396356970071793,-.03621035814285278},
    {-1.2653687484562397,-16.64188445871696,27.949032866469274,96.06096442333323,-21.371134925051592,2726.4189752682005,-.29032737016677856,.11218670010566711}
};
static void sequence(int flag)
{
    legacy_rvd_controls c=init(flag);s.phase=.99999f;
    for(unsigned i=0;i<LEGACY_RVD_WORDS;i++)s.ring[i]=((int)(i*17u%251u)-125)/1024.0f;
    for(unsigned i=0;i<256;i++)s.short_ring[i]=((int)i-128)/1024.0f;
    double a[8]={0};legacy_rv_pair y={0};
    for(unsigned i=0;i<1024;i++){y=legacy_rvd_tick(&s,&c,((int)(i%37)-18)/512.0f);a[0]+=y.a;a[1]+=y.b;a[2]+=(double)y.a*y.a;a[3]+=(double)y.b*y.b;}
    for(unsigned i=0;i<LEGACY_RVD_WORDS;i++){a[4]+=s.ring[i];a[5]+=(double)s.ring[i]*s.ring[i];}
    a[6]=y.a;a[7]=y.b;for(unsigned i=0;i<8;i++)near(a[i],seq[flag][i],i<6?3e-4:2e-6,&max_seq);
    near(s.phase,.03171297535300255,1e-7,&max_seq);check(s.cursor==0);
}
static void impulse(int flag)
{
    legacy_rvd_controls c=init(flag);memset(&s,0,sizeof s);double energy=0;float peak=0;
    for(unsigned i=0;i<65536;i++){legacy_rv_pair y=legacy_rvd_tick(&s,&c,i==0?.12f:0);check(isfinite(y.a)&&isfinite(y.b));peak=fmaxf(peak,fmaxf(fabsf(y.a),fabsf(y.b)));energy+=(double)y.a*y.a+(double)y.b*y.b;}
    check(energy>0&&isfinite(energy));check(peak<10);check(s.cursor==0);
    for(unsigned i=0;i<LEGACY_RVD_WORDS;i++)check(isfinite(s.ring[i]));
    printf("Default flag%d synthetic impulse peak %.8g energy %.8g\n",flag,peak,energy);
}
int main(void)
{
    for(int flag=0;flag<2;flag++){fixture(flag);sequence(flag);impulse(flag);}
    printf("PASS %u checks, max fixture out %.9g state %.9g, sequence aggregate %.9g\n",checks,max_out,max_mem,max_seq);return 0;
}
