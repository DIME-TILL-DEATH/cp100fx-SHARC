#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../source/nam/nam_a2_ref.h"
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#e); return 1; } } while (0)
static unsigned int kernel(unsigned int l){return(l==14u||l==15u)?15u:6u;}
static void identity_residuals(float*w,unsigned int c){unsigned int o=c,l,i,j;for(l=0;l<23u;++l){unsigned int r=o+c*c*kernel(l)+2u*c;if(l!=22u)for(i=0;i<c;++i)for(j=0;j<c;++j)w[r+i*c+j]=(i==j)?1.0f:0.0f;o=r+c*c+c;}}
static int test_channels(unsigned int c){const unsigned int wc=nam_a2_ref_weight_count(c),hc=nam_a2_ref_history_floats(c);const float in[8]={.1f,.2f,-.5f,.75f,0.f,.33f,-.1f,.9f};float out[8],*w=(float*)calloc(wc,sizeof(float)),*h=(float*)calloc(hc,sizeof(float));nam_a2_state s;unsigned int o=c,l,i;CHECK(w&&h);CHECK((c==3u&&wc==1871u&&hc==19110u)||(c==8u&&wc==12146u&&hc==50960u));w[0]=1.f;identity_residuals(w,c);for(l=0;l<23u;++l){unsigned int m=o+c*c*kernel(l)+c;if(l==22u)w[m]=1.f;o=m+c+c*c+c;}w[o+15u]=1.f;w[o+c*16u]=0.f;w[o+c*16u+1u]=1.f;CHECK(nam_a2_ref_init(&s,c,w,wc,h,hc)==0);nam_a2_ref_process(&s,in,out,8u);for(i=0;i<8u;++i){float e=in[i]>=0.f?in[i]:in[i]*.01f;CHECK(fabsf(out[i]-e)<1.e-6f);}nam_a2_ref_reset(&s);nam_a2_ref_process(&s,in,out,8u);for(i=0;i<8u;++i){float e=in[i]>=0.f?in[i]:in[i]*.01f;CHECK(fabsf(out[i]-e)<1.e-6f);}free(h);free(w);return 0;}
int main(void){CHECK(nam_a2_ref_weight_count(4u)==0u);CHECK(nam_a2_ref_history_floats(4u)==0u);CHECK(test_channels(3u)==0);CHECK(test_channels(8u)==0);puts("A2-Lite/A2-Full reference smoke tests passed");return 0;}
