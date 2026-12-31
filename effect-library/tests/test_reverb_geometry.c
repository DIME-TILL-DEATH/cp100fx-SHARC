#include "kernels/reverb_classic.h"
#include "kernels/reverb_network.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned maxu(unsigned a,unsigned b){return a>b?a:b;}
static unsigned network_words(unsigned type,float scale){
    legacy_rv_layout p;
    unsigned high=11;
    assert(legacy_rv_setup(&p,type,scale));
    for(unsigned i=0;i<15;i++){
        high=maxu(high,p.begin[i]);high=maxu(high,p.end[i]);
    }
    for(unsigned i=0;i<p.count;i++){
        high=maxu(high,p.l[i]);high=maxu(high,p.r[i]);
    }
    for(unsigned i=0;i<(type==3?1u:8u);i++)high=maxu(high,p.last+p.shift[i]);
    high=maxu(high,p.last);
    const unsigned width=type>=5?0u:(unsigned)(255.f*scale);
    high=maxu(high,p.begin[3]+p.mod[0]+width+1u);
    high=maxu(high,p.begin[9]+p.mod[1]+width+1u);
    assert(high<LEGACY_RV_RING);
    return high+1;
}
int main(int argc,char **argv){
    const int csv=argc==2&&!strcmp(argv[1],"--csv");
    const unsigned caps[]={64,96,128,192,256,512};
    unsigned limits[6]={0},classic_max=0;
    if(csv)puts("size,classic_words,hall_words,room_words,plate_words,gated_words,reverse_words");
    for(unsigned v=0;v<=127;v++){
        legacy_rvd_controls p={0};
        legacy_rvd_lengths(&p,legacy_rvd_scale(legacy_rvd_size_word(v)));
        assert(legacy_rvd_valid(&p));
        classic_max=maxu(classic_max,p.used_words);
        float n=legacy_rv_n(v),scale=v==127?6.f:.3f+5.7f*n*n;
        unsigned a[6]={p.used_words,network_words(1,scale),network_words(2,scale),
            network_words(3,scale),network_words(5,scale),network_words(6,scale)};
        unsigned max=0;for(unsigned i=0;i<6;i++)max=maxu(max,a[i]);
        for(unsigned i=0;i<6;i++)if(max<=caps[i]*256u)limits[i]=v;
        if(csv)printf("%u,%u,%u,%u,%u,%u,%u\n",v,a[0],a[1],a[2],a[3],a[4],a[5]);
    }
    assert(classic_max==223948u);
    if(!csv){for(unsigned i=0;i<6;i++)printf("core budget %u KiB: common max Size %u\n",caps[i],limits[i]);puts("All 128 geometry settings within full ring capacity");}
    return 0;
}
