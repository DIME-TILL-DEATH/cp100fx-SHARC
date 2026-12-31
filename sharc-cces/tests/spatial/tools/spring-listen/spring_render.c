/* Offline adapter: calls the real standalone effects, never reimplements DSP. */
#include "fx_reverb_spring_parametric.h"
#include "fx_reverb_spring_hybrid.h"
#include "fx_reverb_legacy_spring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
static int number(const char *s,unsigned *v){
    char *end;errno=0;unsigned long n=strtoul(s,&end,10);
    if(errno||end==s||*end||n>127u)return 0;
    *v=(unsigned)n;return 1;
}
int main(int argc,char **argv){
    /* mode in.f32 out.f32 ir.f32|- decay dwell tone drip tail legacyTime legacySize */
    static fx_reverb_spring_parametric parametric;static fx_reverb_spring_hybrid hybrid;static fx_reverb_legacy_spring legacy;
    static float ir[SPRING_CORE_IR_MAX+1u];float inter[64],l[32],r[32];
    unsigned raw[7];int rc=1,mode;size_t n;
    FILE *in=0,*out=0,*imp=0;
    if(argc!=12){fprintf(stderr,"usage: spring_render legacy|parametric|hybrid in.f32 out.f32 ir.f32|- decay dwell tone drip tail legacyTime legacySize\n");return 2;}
    mode=!strcmp(argv[1],"legacy")?0:!strcmp(argv[1],"parametric")?1:!strcmp(argv[1],"hybrid")?2:-1;
    if(mode<0)return 2;
    for(unsigned i=0;i<7;i++)if(!number(argv[5+i],raw+i))return 2;
    if(mode==0){
        static float legacy_mem[2u*fx_reverb_legacy_spring_voice_words];
        if(!fx_reverb_legacy_spring_init(&legacy,legacy_mem,legacy_mem+fx_reverb_legacy_spring_voice_words,fx_reverb_legacy_spring_voice_words))goto fail;
        if(!fx_reverb_legacy_spring_set(&legacy,0,127)||!fx_reverb_legacy_spring_set(&legacy,2,raw[5])||
           !fx_reverb_legacy_spring_set(&legacy,3,raw[6])||!fx_reverb_legacy_spring_set(&legacy,FX_ENABLE,1))goto fail;
    }else{
        fx_reverb_spring_parametric_init(&parametric);fx_reverb_spring_hybrid_init(&hybrid);
        if(mode==2){
            imp=fopen(argv[4],"rb");if(!imp)goto fail;
            /* Read bytes to reject truncated non-float data and oversize banks. */
            n=fread(ir,1,sizeof ir,imp);
            if(ferror(imp)||!n||n%sizeof(float)||n/sizeof(float)>SPRING_CORE_IR_MAX||!feof(imp))goto fail;
            if(!fx_reverb_spring_hybrid_bind_ir(&hybrid,FX_SPRING_TANK,ir,(unsigned)(n/sizeof(float))))goto fail;
        }
        /* Use Tank as a temporary slot for the caller-selected audition IR.
         * This is not a classification of arbitrary input IRs. */
#define SET(p,v) (mode==1?fx_reverb_spring_parametric_set(&parametric,p,v):fx_reverb_spring_hybrid_set(&hybrid,p,v))
        if(!SET(FX_SPRING_MIX,127)||!SET(FX_SPRING_DECAY,raw[0])||
           !SET(FX_SPRING_DWELL,raw[1])||!SET(FX_SPRING_TONE,raw[2])||
           !SET(FX_SPRING_DRIP,raw[3])||!SET(FX_SPRING_TAIL_LEVEL,raw[4])||
           !SET(FX_ENABLE,1))goto fail;
#undef SET
    }
    in=fopen(argv[2],"rb");out=fopen(argv[3],"wb");if(!in||!out)goto fail;
    while((n=fread(inter,1,sizeof inter,in))!=0){
        if(n%(2u*sizeof(float)))goto fail;
        unsigned frames=(unsigned)(n/(2u*sizeof(float)));
        for(unsigned i=0;i<frames;i++){
            l[i]=inter[2*i];r[i]=inter[2*i+1];if(!isfinite(l[i])||!isfinite(r[i]))goto fail;
        }
        /* Give every tank the same L-only excitation. Legacy downmix sees
         * dual mono here; original stereo dry is retained by the workbench. */
        if(mode==0)for(unsigned i=0;i<frames;i++)r[i]=l[i];
        int ok=mode==0?fx_reverb_legacy_spring_process(&legacy,(fx_block){l,r,frames}):(mode==1?fx_reverb_spring_parametric_process(&parametric,(fx_block){l,r,frames}):fx_reverb_spring_hybrid_process(&hybrid,(fx_block){l,r,frames}));
        if(ok<0)goto fail;
        for(unsigned i=0;i<frames;i++){
            if(!isfinite(l[i])||!isfinite(r[i]))goto fail;
            inter[2*i]=l[i];inter[2*i+1]=r[i];
        }
        if(fwrite(inter,1,n,out)!=n)goto fail;
    }
    if(ferror(in))goto fail;
    rc=0;
fail:
    if(imp)fclose(imp);
    if(in)fclose(in);
    if(out&&fclose(out))rc=1;
    if(rc)fprintf(stderr,"spring_render: invalid input, IR, settings or I/O error\n");
    return rc;
}
