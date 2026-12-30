#include "../../source/modules/early_reflections/early_reflections.h"
#include "reference/fx_early_reflections.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static cp100fx_er_context_t a,b;
static fx_early_reflections ref;
static float rings_a[CP100FX_ER_EXTERNAL_WORDS],rings_b[CP100FX_ER_EXTERNAL_WORDS];
static float l[32],r[32],rl[32],rr[32],other_l[32],other_r[32];
#define OPS cp100fx_early_reflections_stereo
static void set(unsigned p,unsigned v)
{
    unsigned internal=p==FX_ENABLE?CP100FX_DSP_PARAM_ENABLE:
        p==FX_TAILS?CP100FX_DSP_PARAM_FX_TAILS:CP100FX_DSP_PARAM_FX_BASE+p;
    assert(OPS.set_parameter(&a,internal,v)==fx_early_reflections_set(&ref,p,v));
}
static void tick(unsigned n,unsigned frames,int silent)
{
    for(unsigned i=0;i<32u;++i){
        l[i]=rl[i]=silent?0.f:.06f*sinf((float)(n*32u+i)*.137f);
        r[i]=rr[i]=silent?0.f:.04f*cosf((float)(n*32u+i)*.09f);
        other_l[i]=.02f;other_r[i]=-.01f;
    }
    cp100fx_dsp_block_t block={l,r,frames},other={other_l,other_r,frames};
    int wanted=fx_early_reflections_process(&ref,(fx_block){rl,rr,frames});
    int got=OPS.needs_process(&a)?OPS.process(&a,&block):0;
    assert(OPS.process(&b,&other)>0);
    assert(got==wanted);
    for(unsigned i=0;i<32u;++i){
        assert(isfinite(l[i])&&isfinite(r[i]));
        assert(l[i]==rl[i]&&r[i]==rr[i]);
    }
}
/* Independent original wrap loop: verify all cursor positions, including
 * unequal L/R cursors, and compare the entire state after every tick. */
static float original_fir(legacy_time_fir *s,float x)
{
    s->ring[s->cursor]=x;s->cursor=(s->cursor+1u)&63u;
    float a=0.f;
    for(unsigned i=0u;i<64u;++i)a+=legacy_time_fir_coeff[i]*s->ring[(s->cursor+i)&63u];
    return a;
}
static void paired_fir_test(void)
{
    for(unsigned unequal=0u;unequal<2u;++unequal){
        for(unsigned cursor=0u;cursor<64u;++cursor){
            legacy_time_fir l={0},r={0},a,b;
            l.cursor=cursor;r.cursor=(cursor+unequal)&63u;
            for(unsigned i=0u;i<64u;++i){
                l.ring[i]=(float)((int)i-32)*.001f;
                r.ring[i]=(float)(31-(int)i)*.002f;
            }
            a=l;b=r;
            for(unsigned n=0u;n<130u;++n){
                float x=(float)((int)(n%17u)-8)*.03125f;
                float y=(float)((int)(n%23u)-11)*.015625f;
                float al=original_fir(&a,x),br=original_fir(&b,y);
                legacy_rv_pair v=cp100fx_er_fir_pair(&l,&r,x,y);
                assert(v.a==al&&v.b==br);
                assert(l.cursor==a.cursor&&r.cursor==b.cursor);
                assert(!memcmp(l.ring,a.ring,sizeof l.ring));
                assert(!memcmp(r.ring,b.ring,sizeof r.ring));
            }
        }
    }
}
int main(void)
{
    paired_fir_test();
    assert(!OPS.init(&a));
    assert(!cp100fx_er_bind(&a,rings_a,CP100FX_ER_EXTERNAL_WORDS-1u));
    assert(cp100fx_er_bind(&a,rings_a,CP100FX_ER_EXTERNAL_WORDS));
    assert(cp100fx_er_bind(&b,rings_b,CP100FX_ER_EXTERNAL_WORDS));
    assert(OPS.init(&a)&&OPS.reset(&a)&&OPS.init(&b));
    fx_early_reflections_init(&ref);
    assert(OPS.set_parameter(&b,CP100FX_DSP_PARAM_ENABLE,1u));
    set(0,127u);set(FX_ENABLE,1u);
    for(unsigned n=0;n<512u;++n)tick(n,32u,0);
    set(1,100u);
    tick(512u,17u,0);
    set(1,90u); /* busy: reject while retiring */
    for(unsigned n=513u;n<600u;++n)tick(n,32u,0);
    set(FX_TAILS,0u);
    for(unsigned n=600u;n<605u;++n)tick(n,32u,0);
    set(1,90u);
    for(unsigned n=605u;n<640u;++n)tick(n,32u,0);
    set(FX_TAILS,1u);set(FX_ENABLE,0u);
    for(unsigned n=640u;n<900u;++n)tick(n,32u,1);
    assert(OPS.needs_process(&a)); /* preserved tail, not hard bypass */
    set(FX_ENABLE,1u);
    for(unsigned n=900u;n<960u;++n)tick(n,31u,0);
    set(FX_TAILS,0u);set(FX_ENABLE,0u);
    for(unsigned n=960u;n<970u;++n)tick(n,32u,1);
    assert(!OPS.needs_process(&a));
    set(FX_ENABLE,1u);
    for(unsigned n=970u;n<990u;++n)tick(n,32u,0);
    l[0]=NAN;memcpy(rl,l,sizeof l);
    assert(OPS.process(&a,&(cp100fx_dsp_block_t){l,r,32u})<0);
    assert(!memcmp(l,rl,sizeof l)&&!OPS.needs_process(&a));
    puts("Early Reflections native stereo: reference parity, independent rings, geometry retirement, tails and fault PASS");
    return 0;
}
