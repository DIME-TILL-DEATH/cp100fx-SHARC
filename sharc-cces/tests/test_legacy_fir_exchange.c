#include "legacy_fir_exchange.h"
#include <assert.h>
#include <stdio.h>
static legacy_fir_exchange_state s;
static float ir[8192],history[8192];
int main(void)
{
    unsigned checks=0;
#define CHECK(x) do{assert(x);checks++;}while(0)
    CHECK(legacy_ir_pcm24(0x800000ffu)==-8388608.0f*1.1899999918796311e-7f);
    CHECK(legacy_ir_pcm24(0x7fffffffu)==8388607.0f*1.1899999918796311e-7f);
    CHECK(legacy_ir_pcm24(0xffffff00u)==-1.1899999918796311e-7f);
    CHECK(legacy_ir_pcm24(0xffu)==0);
    legacy_amp_controls a={1.3f,.7f,.8f,1,1};
    legacy_cab_controls c={.8f,1,1};legacy_fir_latches l={0};
    float pa=legacy_amp_route(&l,&a,.2f,.31f);
    CHECK(fabsf(pa-.48380327224731445f)<1e-7f);CHECK(pa==l.amp_input);
    a.flat=0;CHECK(legacy_amp_route(&l,&a,.2f,.31f)==.31f);
    a.enabled=0;float held=l.amp_input;CHECK(legacy_amp_route(&l,&a,-1,.31f)==-1&&l.amp_input==held);
    CHECK(legacy_cab_route(&l,&c,pa,.67f)==.67f&&l.cab_input==pa);
    c.wet=0;CHECK(legacy_cab_route(&l,&c,.23f,.67f)==.23f&&l.cab_input==.23f);
    c.enabled=0;CHECK(legacy_cab_route(&l,&c,-.5f,.67f)==-.5f&&l.cab_input==.23f);
    float ci[24],ai[24],ar[24],cr[24],br[24],co[24],ao[24];
    s.cab_cursor=4115;s.amp_cursor=1043;
    for(unsigned i=0;i<4119;i++)s.primary[i]=(float)i;
    for(unsigned i=0;i<24;i++){ci[i]=.01f*i;ai[i]=-.01f*i;ar[i]=.3f;cr[i]=.4f;br[i]=.5f;}
    legacy_fir_exchange24(&s,.8f,ci,ai,ar,cr,br,co,ao);
    CHECK(s.cab_cursor==20&&s.amp_cursor==20);
    for(unsigned i=0;i<24;i++){
        unsigned ca=(4115+i)%4119,cb=(1043+i)%1047;
        CHECK(s.auxiliary[ca]==(float)ca);CHECK(s.primary[ca]==ci[i]);CHECK(s.amp[cb]==ai[i]);
        CHECK(co[i]==((ar[i]+cr[i])*.5f)*.8f&&ao[i]==br[i]);
    }
    /* Full chronological IR8192 impulse, including both halves. */
    ir[0]=1;ir[4095]=.5f;ir[4096]=-.25f;ir[8191]=.125f;
    unsigned cursor=0;
    for(unsigned i=0;i<8193;i++){float y=legacy_ir_direct_tick(history,&cursor,ir,8192,i==0?1:0);CHECK(y==(i<8192?ir[i]:0));}
    printf("legacy_fir_exchange PASS %u\n",checks);return 0;
}
