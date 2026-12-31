#include FX_TEST_HEADER
#include FX_TEST_MODULE_HEADER
#include "../../source/dsp/dsp_chain.h"
#include "../../source/config.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define CAT0(a,b) a##b
#define CAT(a,b) CAT0(a,b)
#define STR0(x) #x
#define STR(x) STR0(x)
#define TYPE CAT(fx_,FX_TEST_NAME)
#define API(suffix) CAT(TYPE,suffix)
#if defined(FX_TEST_MOD_SHARED)
#define MODULE CAT(CAT(cp100fx_,FX_TEST_NAME),_shared_stereo)
#elif defined(FX_TEST_TREMOLO_CONTROL)
#define MODULE cp100fx_tremolo_control_stereo
#elif defined(FX_TEST_CHORUS_BLOCK)
#define MODULE cp100fx_chorus_block_stereo
#elif defined(FX_TEST_TREMOLO_SINE)
#define MODULE cp100fx_tremolo_sine_probe_stereo
#elif defined(FX_TEST_EQ_DIRECT)
#define MODULE CAT(CAT(cp100fx_,FX_TEST_NAME),_asm_direct_stereo)
#elif defined(FX_TEST_EQ_ASM)
#define MODULE CAT(CAT(cp100fx_,FX_TEST_NAME),_asm_probe_stereo)
#else
#define MODULE CAT(CAT(cp100fx_,FX_TEST_NAME),_stereo)
#endif
#define INSTANCE CAT(CAT(cp100fx_,FX_TEST_NAME),_instance_t)

static INSTANCE primary, secondary;
static TYPE reference;
static float l[32], r[32], expected_l[32], expected_r[32];

static void compare_sample(float actual,float expected)
{
#if defined(FX_TEST_TREMOLO_CONTROL)
    assert(fabsf(actual-expected)<=.0031f);
#elif CP100FX_TREMOLO_FAST_SAW
    /* Candidate gain difference is bounded; never relax the exact build. */
    assert(fabsf(actual-expected)<=2e-6f);
#else
    assert(actual==expected);
#endif
}
static void input(unsigned block)
{
    for (unsigned i=0;i<32u;++i) {
#if CP100FX_TREMOLO_FAST_SAW
        l[i]=sinf((float)(block*32u+i)*.137f);
        r[i]=cosf((float)(block*32u+i)*.09f);
#else
        l[i]=.06f*sinf((float)(block*32u+i)*.137f);
        r[i]=.04f*cosf((float)(block*32u+i)*.09f);
#endif
    }
    memcpy(expected_l,l,sizeof l);
    memcpy(expected_r,r,sizeof r);
}

static void set(unsigned p,unsigned v)
{
    unsigned internal = p == FX_ENABLE ? CP100FX_DSP_PARAM_ENABLE :
        p == FX_TYPE ? CP100FX_DSP_PARAM_FX_TYPE :
        p == FX_TIME_MS ? CP100FX_DSP_PARAM_FX_TIME_MS :
        p == FX_FREQUENCY_HZ ? CP100FX_DSP_PARAM_FX_FREQUENCY_HZ :
        CP100FX_DSP_PARAM_FX_BASE+p;
    assert(MODULE.set_parameter(&primary,internal,v) == API(_set)(&reference,p,v));
}

static void tick_frames(unsigned n,unsigned frames)
{
    input(n);
    cp100fx_dsp_block_t b = {l,r,frames};
    fx_block ref = {expected_l,expected_r,frames};
    int wanted=API(_process)(&reference,ref);
    /* Interleave a second instance of the same type with different controls
     * and input; it must not affect the first instance or its reference. */
    float other_l[32], other_r[32];
    for (unsigned i=0;i<32u;++i) {
        other_l[i] = -.03f;
        other_r[i] = .02f;
    }
    cp100fx_dsp_block_t other = {other_l,other_r,frames};
    assert(MODULE.process(&secondary,&other)>0);
    int got=MODULE.needs_process(&primary)?MODULE.process(&primary,&b):0;
    assert(got==wanted);
    for (unsigned i=0;i<32u;++i) {
        assert(isfinite(l[i])&&isfinite(r[i]));
        compare_sample(l[i],expected_l[i]);compare_sample(r[i],expected_r[i]);
    }
}

static void tick(unsigned n){tick_frames(n,32u);}

#if defined(FX_TEST_TREMOLO_CONTROL)
#define MONO_MODULE cp100fx_tremolo_control_mono
#elif defined(FX_TEST_CHORUS_BLOCK)
#define MONO_MODULE cp100fx_chorus_block_mono
#elif defined(FX_TEST_TREMOLO_SINE)
#define MONO_MODULE cp100fx_tremolo_sine_probe_mono
#elif defined(FX_TEST_EQ_ASM)
#define MONO_MODULE CAT(CAT(cp100fx_,FX_TEST_NAME),_asm_probe_mono)
#else
#define MONO_MODULE CAT(CAT(cp100fx_,FX_TEST_NAME),_mono)
#endif
#define MONO_INSTANCE CAT(CAT(cp100fx_,FX_TEST_NAME),_mono_instance_t)
static MONO_INSTANCE mono;
static TYPE mono_oracle;
static float mono_input[32], oracle_l[32], oracle_r[32];

static void mono_set(unsigned p,unsigned v)
{
    unsigned internal=p==FX_ENABLE?CP100FX_DSP_PARAM_ENABLE:
        p==FX_TYPE?CP100FX_DSP_PARAM_FX_TYPE:
        p==FX_TIME_MS?CP100FX_DSP_PARAM_FX_TIME_MS:
        p==FX_FREQUENCY_HZ?CP100FX_DSP_PARAM_FX_FREQUENCY_HZ:
        CP100FX_DSP_PARAM_FX_BASE+p;
    assert(MONO_MODULE.set_parameter(&mono,internal,v)==API(_set)(&mono_oracle,p,v));
}

static void mono_tick(unsigned n,unsigned frames)
{
    for(unsigned i=0u;i<32u;++i)
        mono_input[i]=oracle_l[i]=oracle_r[i]=(CP100FX_TREMOLO_FAST_SAW?1.f:.02f)*sinf((float)(n*32u+i)*.037f);
    cp100fx_dsp_block_t b={mono_input,0,frames};
    fx_block ref={oracle_l,oracle_r,frames};
    int wanted=API(_process)(&mono_oracle,ref);
    int got=MONO_MODULE.needs_process(&mono)?MONO_MODULE.process(&mono,&b):0;
    assert(wanted==got);
    for(unsigned i=0u;i<32u;++i){
        assert(isfinite(mono_input[i]));
        compare_sample(mono_input[i],oracle_l[i]);
    }
}

static void test_mono(void)
{
    assert(MONO_MODULE.channels==CP100FX_DSP_MONO);
    assert(MONO_MODULE.type==MODULE.type && MONO_MODULE.storage_size==sizeof(MONO_INSTANCE));
    if (MODULE.type == CP100FX_FX_TYPE_CHORUS || MODULE.type == CP100FX_FX_TYPE_COMPRESSOR)
        assert(sizeof(MONO_INSTANCE)==sizeof(INSTANCE));
    else
        assert(sizeof(MONO_INSTANCE)<sizeof(INSTANCE));
    assert(MONO_MODULE.init(&mono)&&MONO_MODULE.reset(&mono));
    API(_init)(&mono_oracle);
    API(_reset)(&mono_oracle);
    mono_tick(0u,32u);
    mono_set(FX_ENABLE,1u);
    unsigned n=1u;
    /* Exercise every mode/parameter with bounded control combinations. */
    for(unsigned p=0u;p<17u;++p){
        unsigned values[]={0u,1u,2u,3u,4u,5u,6u,15u,48u,127u,255u,256u};
        for(unsigned v=0u;v<sizeof values/sizeof values[0];++v){
            mono_set(p,values[v]);
            mono_set(p,values[v]<7u?values[v]:1u);
            for(unsigned k=0u;k<3u;++k)mono_tick(n++,32u);
        }
    }
    if(MODULE.type==CP100FX_FX_TYPE_CHORUS){
        mono_set(0,64u);mono_set(1,96u);mono_set(2,64u);mono_set(3,64u);mono_set(5,20u);
        for(unsigned type=0u;type<6u;++type){
            mono_set(4,type);
            for(unsigned k=0u;k<192u;++k)mono_tick(n++,32u);
        }
    }
    mono_set(FX_TIME_MS,200u);
    mono_set(FX_FREQUENCY_HZ,1000u);
    for(unsigned k=0u;k<160u;++k)mono_tick(n++,32u);

    mono_set(FX_ENABLE,0u);
    for(unsigned k=0u;k<2u;++k)mono_tick(n++,17u);
    mono_set(FX_ENABLE,1u);
    for(unsigned k=0u;k<5u;++k)mono_tick(n++,31u);
    mono_set(FX_ENABLE,0u);
    for(unsigned k=0u;k<5u;++k)mono_tick(n++,32u);
    assert(!MONO_MODULE.needs_process(&mono));
    mono_tick(n++,32u);

    assert(MONO_MODULE.set_parameter(&mono,CP100FX_DSP_PARAM_ENABLE,1u));
    cp100fx_dsp_block_t bad={mono_input,oracle_r,32u};
    memcpy(oracle_l,mono_input,sizeof mono_input);
    assert(MONO_MODULE.process(&mono,&bad)<0);
    assert(!memcmp(mono_input,oracle_l,sizeof mono_input));
    assert(MONO_MODULE.set_parameter(&mono,CP100FX_DSP_PARAM_ENABLE,0u));
    assert(MONO_MODULE.init(&mono)&&MONO_MODULE.reset(&mono));
    assert(MONO_MODULE.set_parameter(&mono,CP100FX_DSP_PARAM_ENABLE,1u));
    mono_input[31]=NAN;
    memcpy(oracle_l,mono_input,sizeof mono_input);
    cp100fx_dsp_block_t nonfinite={mono_input,0,32u};
    assert(MONO_MODULE.process(&mono,&nonfinite)<0);
    assert(!memcmp(mono_input,oracle_l,sizeof mono_input));
    assert(!MONO_MODULE.needs_process(&mono));
    printf("%s: mono context=%zu stereo context=%zu host octets; mono L parity PASS\n",
           STR(FX_TEST_NAME),sizeof(MONO_INSTANCE),sizeof(INSTANCE));
}

#ifdef FX_TEST_POWER_AMP
static void test_banks(void)
{
    /* Every original bank, including Flat and type2/3 scaling. */
    for(unsigned type=0u;type<=22u;++type){
        assert(MODULE.init(&primary)&&MODULE.reset(&primary));
        API(_init)(&reference);
        set(FX_TYPE,type);
        assert(!MODULE.set_parameter(&primary,CP100FX_DSP_PARAM_FX_TYPE,23u));
        set(FX_ENABLE,1u);
        set(FX_TYPE,(type+1u)%23u); /* both reject while active */
        for(unsigned j=0u;j<40u;++j)tick(j);
        set(FX_ENABLE,0u);
        for(unsigned j=0u;j<4u;++j)tick(40u+j);
        assert(!MODULE.needs_process(&primary));
        set(FX_TYPE,(type+1u)%23u);
        set(FX_ENABLE,1u);
        tick(45u);
        assert(MONO_MODULE.init(&mono)&&MONO_MODULE.reset(&mono));
        API(_init)(&mono_oracle);
        mono_set(FX_TYPE,type);
        mono_set(FX_ENABLE,1u);
        for(unsigned j=0u;j<40u;++j)mono_tick(j,32u);
    }
    puts("Power Amp: all 23 bank selectors, off-only replacement and mono/stereo parity PASS");
}
#endif
int main(void)
{
    assert(!MODULE.set_parameter(&primary,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(MODULE.init(&primary) && MODULE.reset(&primary));
    assert(MODULE.channels==2u && MODULE.storage_size==sizeof(INSTANCE));
    assert(MODULE.init(&secondary) && MODULE.reset(&secondary));
    assert(MODULE.set_parameter(&secondary,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(MODULE.set_parameter(&secondary,CP100FX_DSP_PARAM_FX_BASE,0u));
    API(_init)(&reference);
    API(_reset)(&reference);
    assert(!MODULE.needs_process(&primary));
    tick(0);

    /* Two publications before one block: same slot parity, latest wins.
     * Change controls while off, then during the fade and steady state. */
    set(0,10u);
    set(0,20u);
    assert(!MODULE.set_parameter(&primary,CP100FX_DSP_PARAM_FX_BASE,256u));
    assert(!MODULE.set_parameter(&primary,CP100FX_DSP_PARAM_ENABLE,2u));
    assert(!MODULE.set_parameter(&primary,0xffffffffu,0u));
    set(FX_ENABLE,1u);
    for (unsigned j=1u;j<170u;++j) {
        if(j%7u==0u){set(0,10u);set(0,20u);}
        if(j==6u)set(FX_ENABLE,0u);
        if(j==8u)set(FX_ENABLE,1u);
        tick(j);
    }

    /* Exercise every local position with valid and invalid boundaries.
     * The frozen reference validates them; invalid writes cannot publish. */
    for(unsigned p=0;p<17u;++p) {
        /* Use small values; avoid extreme resonance/feedback combinations. */
        set(p,0u); set(p,1u); tick(180u+p);
    }
    set(FX_TIME_MS,200u);
    set(FX_FREQUENCY_HZ,1000u);
    tick(210u);

    if(MODULE.type==CP100FX_FX_TYPE_CHORUS){
        set(0,64u);set(1,96u);set(2,64u);set(3,64u);set(5,20u);
        for(unsigned type=0u;type<6u;++type){
            set(4,type);
            for(unsigned k=0u;k<192u;++k)tick(2000u+type*192u+k);
        }
    }

    /* Tremolo linked mode must not lose the independent B gain when
     * returning from stereo. Exercise both switch directions mid-wave,
     * each waveform and a rapid reversal against the untouched oracle. */
    if(MODULE.type==CP100FX_FX_TYPE_TREMOLO){
        set(0,127u);set(1,127u);set(2,48u);
        for(unsigned type=0u;type<3u;++type){
            set(6,type);set(3,1u);
            for(unsigned k=0u;k<64u;++k)tick(1000u+type*256u+k);
            set(3,0u);tick(1064u+type*256u);
            set(3,1u);tick(1065u+type*256u);
            set(3,0u);
            for(unsigned k=0u;k<64u;++k)tick(1066u+type*256u+k);
        }
    }

    set(FX_ENABLE,0u);
    for(unsigned j=0;j<4u;++j)tick(220u+j);
    assert(!MODULE.needs_process(&primary));
    tick(224u);
    set(FX_ENABLE,1u);
    tick(225u);

#if defined(FX_TEST_EQ_DIRECT) || defined(FX_TEST_MOD_SHARED) || defined(FX_TEST_TREMOLO_CONTROL)
    /* Odd stereo frame counts, incomplete ramp, and an unchanged suffix. */
    tick_frames(230u,17u);
    set(FX_ENABLE,0u);
    tick_frames(231u,31u);
    set(FX_ENABLE,1u);
    tick_frames(232u,1u);
    tick_frames(233u,31u);
#endif
    /* Module fault must leave the entire caller block unchanged. */
    input(226u);
    cp100fx_dsp_block_t bad = {l,r,33u};
    assert(MODULE.process(&primary,&bad)<0);
    assert(!memcmp(l,expected_l,sizeof l)&&!memcmp(r,expected_r,sizeof r));
    assert(!MODULE.needs_process(&primary));
    assert(!MODULE.set_parameter(&primary,CP100FX_DSP_PARAM_ENABLE,1u));
    assert(MODULE.set_parameter(&primary,CP100FX_DSP_PARAM_ENABLE,0u)); /* fault retirement */

    assert(MODULE.init(&primary) && MODULE.reset(&primary));
    assert(MODULE.set_parameter(&primary,CP100FX_DSP_PARAM_ENABLE,1u));
    input(0);
    l[31]=NAN;
    memcpy(expected_l,l,sizeof l);
    cp100fx_dsp_block_t nonfinite = {l,r,32u};
    assert(MODULE.process(&primary,&nonfinite)<0);
    assert(!memcmp(l,expected_l,sizeof l)&&!memcmp(r,expected_r,sizeof r));
    assert(!MODULE.needs_process(&primary));

    printf("%s: state=%zu control=%zu host octets; native module parity/independent contexts/bypass/fault PASS\n",
           STR(FX_TEST_NAME),sizeof(TYPE),sizeof(API(_controls)));
    test_mono();
#ifdef FX_TEST_POWER_AMP
    test_banks();
#endif
    return 0;
}
