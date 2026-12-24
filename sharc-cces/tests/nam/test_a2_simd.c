#include <math.h>
#include <stdio.h>
#include "../../source/nam/nam_a2_simd.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#x); return 1; } } while (0)
static unsigned long rng_next(unsigned long *s) { *s=(*s*1664525ul+1013904223ul)&0xfffffffful; return *s; }
static float rnd(unsigned long *s) { return (float)((int)((rng_next(s)>>8)%2001ul)-1000)*0.0005f; }
static int near(float a,float b) { return isfinite(a)&&isfinite(b)&&fabsf(a-b)<=1.0e-5f*(1.0f+fabsf(b)); }
static int run(unsigned int taps,unsigned long seed) {
 float h[121],w[960],wp[968],b[8],ref[8],sc[8],v2[8],v3[8],v4[8],v5[8];
 unsigned int i,t,c,o;
 for(i=0;i<120;i++) h[i]=rnd(&seed);
 h[120]=0.0f;
 for(i=0;i<960;i++) w[i]=rnd(&seed);
 for(i=0;i<8;i++) b[i]=rnd(&seed);
 for(o=0;o<8;o++){ float s=b[o]; for(t=0;t<taps;t++) for(c=0;c<8;c++) s+=w[(t*8+c)*8+o]*h[t*8+c]; ref[o]=s; }
 CHECK(nam_a2_simd_pair_pack_weights(w,wp,taps)==0);
 CHECK(nam_a2_scalar_conv8_control(h,w,b,sc,taps)==0);
 CHECK(nam_a2_simd_conv8(h,w,b,v2,taps)==0);
 CHECK(nam_a2_simd_pair_conv8(h,wp,b,v3,taps)==0);
 for(o=0;o<4;o++)
     CHECK(nam_a2_simd_pair_asm_conv2(h,wp+o*(taps*16u+2u),b+o*2u,v4+o*2u,taps)==0);
 CHECK(nam_a2_simd_pair_asm_conv8(h,wp,b,v5,taps)==0);
 for(o=0;o<8;o++){ CHECK(near(sc[o],ref[o])); CHECK(near(v2[o],ref[o])); CHECK(near(v3[o],ref[o])); CHECK(near(v4[o],ref[o])); CHECK(near(v5[o],ref[o])); }
 return 0;
}
int main(void) {
 unsigned int i; unsigned long seed=0x13579bdfUL;
 for(i=0;i<100;i++){ CHECK(run(6,seed+i*17ul)==0); CHECK(run(15,seed+i*31ul)==0); }
 puts("A2 scalar / output-SIMD / pair-major / paired-ASM host tests passed");
 return 0;
}
