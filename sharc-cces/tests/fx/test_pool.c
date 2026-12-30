#include "../../source/memory/fx_pool.h"
#include "../../source/config.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#if !CP100FX_NAM_AUDIO_TEST
#define W(n) ((n)*sizeof(float))
static cp100fx_fx_pool_stats_t stats(void)
{
    cp100fx_fx_pool_stats_t s;
    cp100fx_fx_pool_stats(&s);
    return s;
}

static void *take(unsigned id,size_t words)
{
    void *p=cp100fx_fx_pool_allocate(id,W(words));
    assert(p && (uintptr_t)p % W(2u)==0u);
    return p;
}
#endif

int main(void)
{
    cp100fx_fx_pool_init();
#if CP100FX_NAM_AUDIO_TEST
    cp100fx_fx_pool_stats_t s;
    cp100fx_fx_pool_stats(&s);
    assert(!s.capacity && !s.used && !s.largest_free && !s.allocations);
    assert(!cp100fx_fx_pool_allocate(1u,1u));
    puts("Baked NAM pool absent PASS");
#else
    assert(stats().capacity==W(8704u) && stats().largest_free==W(5632u));
    assert(!cp100fx_fx_pool_allocate(0u,W(1u)));
    assert(!cp100fx_fx_pool_allocate(1u,0u));
    assert(!cp100fx_fx_pool_allocate(1u,(size_t)-1));
    void *a=take(1u,1024u), *b=take(2u,1024u), *c=take(3u,1024u);
    assert((uintptr_t)b==(uintptr_t)a+W(1024u) && (uintptr_t)c==(uintptr_t)b+W(1024u));
    memset(b,0x55,W(1024u));
    take(4u,2000u); take(5u,2000u);
    assert(!cp100fx_fx_pool_allocate(4u,W(1u)));
    assert(cp100fx_fx_pool_release(1u) && cp100fx_fx_pool_release(3u));
    assert(stats().largest_free==W(1632u));
    assert(stats().capacity-stats().used==W(3680u));
    assert(!cp100fx_fx_pool_can_replace(6u,W(2048u))); /* fragmentation */
    assert(!cp100fx_fx_pool_can_replace(4u,W(3072u)));
    assert(cp100fx_fx_pool_can_replace(2u,W(3072u))); /* coalesce with own extent */
    for(size_t i=0;i<W(1024u);++i)assert(((unsigned char *)b)[i]==0x55u);
    assert(cp100fx_fx_pool_release(2u));
    assert(take(6u,3072u)==a);
    assert(!cp100fx_fx_pool_release(2u) && !cp100fx_fx_pool_release(0u));
    assert(cp100fx_fx_pool_release(4u) && cp100fx_fx_pool_release(5u));
    assert(stats().largest_free==W(5632u));
    assert(cp100fx_fx_pool_release(6u) && !stats().used);

    /* Metadata exhaustion independent of available SRAM. Odd sizes round
     * to even words; failed requests must not change live extents. */
    for(unsigned i=1u;i<=CP100FX_FX_MAX_ALLOCATIONS;++i)take(i,3u);
    assert(stats().used==W(4u*CP100FX_FX_MAX_ALLOCATIONS));
    assert(!cp100fx_fx_pool_can_replace(99u,W(1u)));
    assert(!cp100fx_fx_pool_allocate(99u,W(1u)));
    assert(cp100fx_fx_pool_can_replace(1u,W(2048u)));
    cp100fx_fx_pool_init();
    assert(!stats().used && stats().largest_free==W(5632u));

    /* Deterministic stress: fill every allocated span with a slot marker,
     * check all live data and non-overlap after each allocation/release. */
    void *live[16]={0};
    size_t sizes[16]={0};
    uint32_t rng=0x9e3779b9u;
    for(unsigned n=0u;n<4000u;++n){
        rng=rng*1664525u+1013904223u;
        unsigned i=(rng>>16)&15u;
        if(live[i]){
            assert(cp100fx_fx_pool_release(i+1u));
            live[i]=0; sizes[i]=0u;
        }else{
            size_t bytes=W(1u+((rng>>2)%2500u));
            int can=cp100fx_fx_pool_can_replace(i+1u,bytes);
            live[i]=cp100fx_fx_pool_allocate(i+1u,bytes);
            assert(can==(live[i]!=0));
            if(live[i]){
                sizes[i]=bytes;
                memset(live[i],(int)i+1,bytes);
            }
        }
        size_t used=0u;
        unsigned count=0u;
        for(unsigned j=0u;j<16u;++j)if(live[j]){
            size_t rounded=(sizes[j]+W(2u)-1u)/W(2u)*W(2u);
            used+=rounded; ++count;
            for(size_t k=0;k<sizes[j];++k)assert(((unsigned char*)live[j])[k]==j+1u);
            for(unsigned k=j+1u;k<16u;++k)if(live[k]){
                size_t other=(sizes[k]+W(2u)-1u)/W(2u)*W(2u);
                uintptr_t x=(uintptr_t)live[j],y=(uintptr_t)live[k];
                assert(x+rounded<=y || y+other<=x);
            }
        }
        assert(stats().used==used && stats().allocations==count);
    }
    for(unsigned i=0;i<16u;++i)if(live[i])assert(cp100fx_fx_pool_release(i+1u));
    assert(!stats().used && stats().largest_free==W(5632u));
    puts("FX allocator alignment, capacity, fragmentation, coalescing and 4000 operations PASS");
#endif
    return 0;
}
