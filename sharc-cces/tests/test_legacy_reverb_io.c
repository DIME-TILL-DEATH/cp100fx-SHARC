#include "../source/legacy_modules/legacy_reverb_io.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static legacy_rv_pre_state pre;
static legacy_rv_state rv;
static unsigned checks;
static void check(int ok){++checks;assert(ok);}
int main(void)
{
    static const unsigned cursor[]={0,1,17,16383},delay[]={0,1,129,16383,16384,16385};
    for(unsigned i=0;i<4;i++)for(unsigned j=0;j<6;j++)for(unsigned k=0;k<2;k++){
        float x=.123f,g=k?1:.7f,f=k?1:.3f;
        pre.cursor=cursor[i];for(unsigned a=0;a<16384;a++)pre.ring[a]=((int)(a*17u%251u)-125)/1024.0f;
        unsigned read=(cursor[i]+delay[j])&16383u;
        float expected=(read==cursor[i]?2*x:pre.ring[read])*g*f;
        check(legacy_rv_pre_tick(&pre,x,delay[j],g,f)==expected);
        check(pre.cursor==((cursor[i]-1u)&16383u));
        for(unsigned a=0;a<16384;a++)check(pre.ring[a]==(a==cursor[i]?2*x:((int)(a*17u%251u)-125)/1024.0f));
    }
    for(unsigned v=0;v<128;v++)check(legacy_rv_predelay_ticks((uint8_t)v)==129*v);
    /* Impulse delay alignment, including zero and maximum. */
    for(unsigned j=0;j<6;j++){
        memset(&pre,0,sizeof pre);
        for(unsigned n=0;n<32768;n++)check(legacy_rv_pre_tick(&pre,n==0?.5f:0,delay[j],1,1)==(n==(delay[j]&16383u)?1:0));
    }
    static const unsigned p[]={0,1,196607};static const float phase[]={0,.5f,1.99999f,2},step[]={0,.000031f,.1f};
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<4;j++)for(unsigned k=0;k<3;k++){
        legacy_rv_controls c={0};rv.cursor=p[i];c.phase=phase[j];float x=c.phase+step[k];if(x>2)x=0;
        legacy_rv_post_tick(&rv,&c,step[k]);check(c.phase==x);check(rv.cursor==(p[i]?p[i]-1:196607));
    }
    printf("PASS %u checks, predelay and common Reverb post-core advance\n",checks);return 0;
}
