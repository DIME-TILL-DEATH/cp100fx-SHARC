#include "../source/memory/spatial_memory.h"
#include <assert.h>
#include <stdio.h>
static float mem[2][32];
static unsigned owners[2];
void *cp100fx_sdram_pool_allocate(unsigned owner,unsigned words)
{
    if(!owner||!words||words>32||owner==owners[0]||owner==owners[1])return 0;
    for(unsigned i=0;i<2;++i)if(!owners[i]){owners[i]=owner;return mem[i];}
    return 0;
}
int cp100fx_sdram_pool_release(unsigned owner)
{
    for(unsigned i=0;i<2;++i)if(owner&&owners[i]==owner){owners[i]=0;return 1;}
    return 0;
}
int main(void)
{
    cp100fx_spatial_memory_t m={0},other={0};
    assert(cp100fx_spatial_memory_acquire(&m,0,1,16));
    assert(!cp100fx_spatial_memory_acquire(&m,1,1,16));
    assert(cp100fx_spatial_memory_acquire(&other,0,2,16));
    assert(!cp100fx_spatial_memory_acquire(&m,1,3,16));
    assert(m.ring[0]&&m.owner[0]==1&&!m.ring[1]);
    m.ring[0][0]=42.f;
    assert(!cp100fx_spatial_memory_release(&other,0,0));
    assert(cp100fx_spatial_memory_release(&other,0,1));
    assert(cp100fx_spatial_memory_acquire(&m,1,3,16));
    assert(m.ring[0]!=m.ring[1]&&m.ring[0][0]==42.f);
    assert(!cp100fx_spatial_memory_release(&m,0,0));
    assert(cp100fx_spatial_memory_release(&m,0,1)&&m.ring[1]);
    assert(cp100fx_spatial_memory_release(&m,1,1)&&!m.ring[0]&&!m.ring[1]);
    puts("Spatial SDRAM leases: one voice, optional spare, wait and quiescence PASS");
    return 0;
}
