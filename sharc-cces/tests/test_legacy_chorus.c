#include "legacy_chorus.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static float lut[3][65536],window[2048];
static legacy_chorus_state s;
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    for(unsigned j=0;j<3;j++)for(unsigned i=0;i<65536;i++)
        lut[j][i]=.5f+.5f*sinf(((i+j*21845u)&65535u)*(6.283185307179586f/65535.0f));
    legacy_chorus_make_window(window);
    CHECK(window[0]==0&&window[2047]==0);
    CHECK(fabsf(window[1023]-1.0f)<1e-6f&&window[1023]==window[1024]);
    for(unsigned i=0;i<2048;i++)CHECK(window[i]==window[2047-i]);
    for(unsigned type=1;type<=6;type++){
        legacy_chorus_controls c={0};
        CHECK(legacy_chorus_set(&c,4,type-1));
        for(unsigned v=0;v<=127;v++){
            CHECK(legacy_chorus_set(&c,1,v));CHECK(legacy_chorus_set(&c,2,v));CHECK(legacy_chorus_set(&c,3,v));
            CHECK(c.width>=0&&c.width<=1534.5f&&c.delay<=1024&&c.step>=0&&c.step<=.0002f);
        }
        CHECK(legacy_chorus_set(&c,0,63));CHECK(legacy_chorus_set(&c,5,32));
        CHECK(!legacy_chorus_set(&c,4,6));CHECK(!legacy_chorus_set(&c,4,127));CHECK(c.type==type);
        memset(&s,0,sizeof s);c.enabled=1;s.ramp=1;
        for(unsigned i=0;i<4096;i++){
            legacy_chorus_pair y=legacy_chorus_tick(&s,&c,(legacy_chorus_pair){i==0?.1f:0,0},lut[0],lut[1],lut[2],window);
            CHECK(isfinite(y.a)&&isfinite(y.b));
            if(type==1||type==3)CHECK(y.a==y.b);
            if(type==4||type==6)CHECK(y.a==-y.b);
        }
        c.enabled=0;unsigned old=s.cursor;
        legacy_chorus_pair y=legacy_chorus_tick(&s,&c,(legacy_chorus_pair){.1f,-.2f},lut[0],lut[1],lut[2],window);
        CHECK(y.a==.1f&&y.b==-.2f);CHECK(s.cursor==((old-1u)&2047u));
    }
    /* One actual restricted-LDR fixture per mode, with explicit controls. */
    static const float expected[6][4]={
        {-.08470763266086578f,-.08470763266086578f,.06399999558925629f,.379800021648407f},
        {-.23757798969745636f,-.08470763266086578f,.06399999558925629f,.379800021648407f},
        {-.13602092862129211f,-.13602092862129211f,.06399999558925629f,.1079702153801918f},
        {-.10197906941175461f,-.13602092862129211f,.06399999558925629f,.1079702153801918f},
        {-.12528666853904724f,-.14795659482479095f,.06399999558925629f,.37f},
        {-.23857486248016357f,.0005748569965362549f,-.01763441227376461f,.37f}
    };
    for(unsigned type=1;type<=6;type++){
        memset(&s,0,sizeof s);s.cursor=1000;s.phase=.31f;s.ramp=.5f;s.held_mod=.37f;
        s.hp=(legacy_first_order_state){.12f,-.04f};s.mid_hp=(legacy_first_order_state){.15f,-.12f};s.mid_lp=(legacy_first_order_state){.21f,-.03f};
        for(unsigned i=0;i<2048;i++){s.ring[i]=(float)(sin(i*.071)*.4);window[i]=(float)sqrt((double)(i<1024?i:2047-i)/1023);}
        legacy_chorus_controls c={0};c.type=type;c.step=.0001f;c.width=100;c.delay=181;c.dry=.7f;c.wet=.6f;c.enabled=1;c.hp=(legacy_first_order_coeff){.8f,-.8f,.6f};
        unsigned idx=(unsigned)((s.phase+c.step)*65535.0f);
        for(unsigned j=0;j<3;j++)lut[j][idx]=(float)(.5+.5*sin(((idx+j*21845u)&65535u)*6.283185307179586/65535));
        legacy_chorus_pair y=legacy_chorus_tick(&s,&c,(legacy_chorus_pair){.23f,-.17f},lut[0],lut[1],lut[2],window);
        const float *e=expected[type-1];
        CHECK(fabsf(y.a-e[0])<1e-7f);CHECK(fabsf(y.b-e[1])<1e-7f);
        CHECK(fabsf(s.ring[1000]-e[2])<1e-7f);CHECK(s.held_mod==e[3]);
        CHECK(s.cursor==999);CHECK(s.phase==.3100999891757965f);CHECK(s.ramp==.5099999904632568f);
        for(unsigned i=0;i<2048;i++)if(i!=1000)CHECK(s.ring[i]==(float)(sin(i*.071)*.4));
    }
    printf("legacy_chorus PASS %u\n",checks);return 0;
}
