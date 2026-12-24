#include <math.h>
#include <stdio.h>
#include <string.h>

#pragma align _LONG
static float dm target_history[183u * 8u];
#pragma align _LONG
static float dm target_expected_history[183u * 8u];
#pragma align _LONG
static float dm target_input[8];
#pragma align _LONG
static float dm target_output[8];
#pragma align _LONG
static float dm target_expected_output[8];
#pragma align _LONG
static float dm target_expected_conv[8];
#pragma align _LONG
static float dm target_ring_conv[8];
#pragma align _LONG
static float dm target_ring_bias[8];
#pragma align _LONG
static float dm target_activation_sum[8];
#pragma align _LONG
static float dm target_expected_sum[8];
#pragma align _LONG
static float pm target_source_conv[15u * 64u];
#pragma align _LONG
static float pm target_pair_conv[4u * (15u * 16u + 2u)];
#pragma align _LONG
static float pm target_conv_bias[8];
#pragma align _LONG
static float pm target_input_mixin[8];
#pragma align _LONG
static float pm target_residual_weights[64];
#pragma align _LONG
static float pm target_residual_bias[8];

#define TARGET_MAGIC 0x4e415354ul
#define TARGET_BUILD_ID 0x53545232ul
typedef struct { unsigned long magic,version,build_id,status,checks_completed;
  unsigned long failure_taps,failure_dilation,failure_code,failure_frame,failure_channel;
  float failure_expected,failure_actual,checksum; unsigned long cycles[2][3]; unsigned long ring_cycles[2][3]; } target_results_t;
volatile target_results_t g_nam_a2_stream_layer_results;
static unsigned long target_rng=0x6d2b79f5ul;
static unsigned long target_rand(void){target_rng=(target_rng*1664525ul+1013904223ul)&0xfffffffful;return target_rng;}
static float target_value(void){return (float)((int)(target_rand()%2001ul)-1000)*0.0007f;}
static int target_close(float a,float b){return a==a && fabsf(a-b)<=2.0e-5f*(1.0f+fabsf(b));}
#pragma align _LONG
static unsigned long dm target_mode1_snapshot;
static unsigned long read_mode1(void){
 asm("#include <def21489.h>");
 asm volatile("R1=M1; M1=1; R0=MODE1; DM(I0,M1)=R0; M1=R1;"
  : : "#i0"(&target_mode1_snapshot) : "r0","r1","m1","memory");
 return target_mode1_snapshot;
}



#include "nam_a2_simd.h"
#include "nam_a2_stream_layer.h"


#define CHANNELS 8u
#define ITERATIONS 32u
#define PROFILE_SAMPLES 3u
static void fail(unsigned int t,unsigned int d,unsigned int c,unsigned int f,unsigned int ch,float e,float a){
 g_nam_a2_stream_layer_results.failure_taps=t;g_nam_a2_stream_layer_results.failure_dilation=d;
 g_nam_a2_stream_layer_results.failure_code=c;g_nam_a2_stream_layer_results.failure_frame=f;
 g_nam_a2_stream_layer_results.failure_channel=ch;g_nam_a2_stream_layer_results.failure_expected=e;
 g_nam_a2_stream_layer_results.failure_actual=a;
}
static void oracle(unsigned int taps,unsigned int dilation,unsigned int ring,unsigned int *pos,float sample,int residual){
 unsigned int i,j,k,o,back=(taps-1u)*dilation,col;float a[8];
 for(i=0;i<8;i++)target_expected_history[*pos*8u+i]=target_input[i];
 col=*pos>=back?*pos-back:*pos+ring-back;
 for(o=0;o<8;o++){float s=target_conv_bias[o];unsigned int p=col;
  for(k=0;k<taps;k++){for(j=0;j<8;j++)s+=target_expected_history[p*8u+j]*target_source_conv[(k*8u+j)*8u+o];
   p+=dilation;if(p>=ring)p-=ring;}
  target_expected_conv[o]=s;s+=target_input_mixin[o]*sample;a[o]=s>=0?s:s*0.01f;target_expected_sum[o]+=a[o];}
 for(o=0;o<8;o++){if(residual){float r=target_residual_bias[o];for(j=0;j<8;j++)r+=a[j]*target_residual_weights[j*8u+o];target_expected_output[o]=target_input[o]+r;}
  else target_expected_output[o]=a[o];}
 *pos=*pos+1u==ring?0u:*pos+1u;
}
static int check_case(unsigned int taps,unsigned int dilation){
 unsigned int i,f,pos=0,refpos=0,ring=(taps-1u)*dilation+1u,frames=ring*3u+11u,mode1_before,mode1_after;
 memset(target_history,0,sizeof(target_history));memset(target_expected_history,0,sizeof(target_expected_history));
 memset(target_activation_sum,0,sizeof(target_activation_sum));memset(target_expected_sum,0,sizeof(target_expected_sum));
 for(i=0;i<taps*64u;i++)target_source_conv[i]=target_value();
 for(i=0;i<8;i++){target_conv_bias[i]=target_value();target_input_mixin[i]=target_value();target_residual_bias[i]=target_value();}
 for(i=0;i<64;i++)target_residual_weights[i]=target_value();
 if(nam_a2_simd_pair_pack_weights(target_source_conv,target_pair_conv,taps)!=0){fail(taps,dilation,1,0,0,0,0);return -1;}
 for(f=0;f<=frames;f++){int residual=(f<frames);float sample=target_value();unsigned int frame_pos=refpos,back=(taps-1u)*dilation,start_column;
  for(i=0;i<8;i++)target_input[i]=target_value();
  oracle(taps,dilation,ring,&refpos,sample,residual);
  if(nam_a2_stream_layer_process8(target_input,sample,target_output,target_activation_sum,target_history,ring,&pos,
      target_pair_conv,target_conv_bias,target_input_mixin,residual?target_residual_weights:0,
      target_residual_bias,taps,dilation,residual)!=0){fail(taps,dilation,2,f,0,0,0);return -1;}
  if(pos!=refpos){fail(taps,dilation,3,f,0,(float)refpos,(float)pos);return -1;}
  start_column=frame_pos>=back?frame_pos-back:frame_pos+ring-back;
  for(i=0;i<8;i++)target_ring_bias[i]=target_conv_bias[i];
  mode1_before=(unsigned int)read_mode1();
  if(nam_a2_simd_pair_asm_ring_conv8(target_history,ring,start_column,dilation,
      target_pair_conv,target_ring_bias,target_ring_conv,taps)!=0){
    fail(taps,dilation,7,f,0,0,0);return -1;
  }
  mode1_after=(unsigned int)read_mode1();
  if(mode1_before!=mode1_after){fail(taps,dilation,9,f,0,(float)mode1_before,(float)mode1_after);return -1;}
  ++g_nam_a2_stream_layer_results.checks_completed;
  for(i=0;i<8;i++){
   if(!target_close(target_ring_conv[i],target_expected_conv[i])){
    fail(taps,dilation,8,f,i,target_expected_conv[i],target_ring_conv[i]);return -1;
   }
   ++g_nam_a2_stream_layer_results.checks_completed;
  }
  for(i=0;i<8;i++){if(!target_close(target_output[i],target_expected_output[i])){fail(taps,dilation,4,f,i,target_expected_output[i],target_output[i]);return -1;}
   if(!target_close(target_activation_sum[i],target_expected_sum[i])){fail(taps,dilation,5,f,i,target_expected_sum[i],target_activation_sum[i]);return -1;}
   ++g_nam_a2_stream_layer_results.checks_completed;}
  if(memcmp(target_history,target_expected_history,ring*8u*sizeof(float))!=0){fail(taps,dilation,6,f,0,0,1);return -1;}
  ++g_nam_a2_stream_layer_results.checks_completed;
 }
 printf("CHECK streaming_layer taps=%u dilation=%u PASS frames=%u (C layer + ring SIMD parity, wrap)\n",taps,dilation,frames+1u);
 return 0;
}
static unsigned long measure(unsigned int taps,unsigned int dilation){
 unsigned int i,pos=0,ring=(taps-1u)*dilation+1u;volatile unsigned int n;unsigned long start;
 memset(target_history,0,ring*8u*sizeof(float));memset(target_activation_sum,0,sizeof(target_activation_sum));
 for(i=0;i<8;i++)target_input[i]=0.1f*(float)(i+1u);
 start=__builtin_emuclk();
 for(n=0;n<ITERATIONS;n++)nam_a2_stream_layer_process8(target_input,0.25f,target_output,target_activation_sum,target_history,ring,&pos,
  target_pair_conv,target_conv_bias,target_input_mixin,target_residual_weights,target_residual_bias,taps,dilation,1);
 return __builtin_emuclk()-start;
}
static void profile(unsigned int ti,unsigned int taps,unsigned int dilation){
 unsigned int i;unsigned long mn=0xfffffffful,mx=0,total=0,st,ov;volatile unsigned int n;
 st=__builtin_emuclk();for(n=0;n<ITERATIONS;n++){}ov=__builtin_emuclk()-st;
 for(i=0;i<PROFILE_SAMPLES;i++){unsigned long v=measure(taps,dilation);v=v>ov?v-ov:0;if(v<mn)mn=v;if(v>mx)mx=v;total+=v;}
 g_nam_a2_stream_layer_results.cycles[ti][0]=mn/ITERATIONS;
 g_nam_a2_stream_layer_results.cycles[ti][1]=total/(PROFILE_SAMPLES*ITERATIONS);
 g_nam_a2_stream_layer_results.cycles[ti][2]=mx/ITERATIONS;
}

static unsigned long measure_ring(unsigned int taps,unsigned int dilation){
 unsigned int i,ring=(taps-1u)*dilation+1u;volatile unsigned int n;unsigned long start;
 memset(target_history,0,ring*8u*sizeof(float));
 for(i=0;i<ring*8u;i++)target_history[i]=0.001f*(float)(i%97u);
 for(i=0;i<8;i++)target_ring_bias[i]=target_conv_bias[i];
 start=__builtin_emuclk();
 for(n=0;n<ITERATIONS;n++)nam_a2_simd_pair_asm_ring_conv8(target_history,ring,0u,dilation,
  target_pair_conv,target_ring_bias,target_ring_conv,taps);
 return __builtin_emuclk()-start;
}
static void profile_ring(unsigned int ti,unsigned int taps,unsigned int dilation){
 unsigned int i;unsigned long mn=0xfffffffful,mx=0,total=0,st,ov;volatile unsigned int n;
 st=__builtin_emuclk();for(n=0;n<ITERATIONS;n++){}ov=__builtin_emuclk()-st;
 for(i=0;i<PROFILE_SAMPLES;i++){unsigned long v=measure_ring(taps,dilation);v=v>ov?v-ov:0;if(v<mn)mn=v;if(v>mx)mx=v;total+=v;}
 g_nam_a2_stream_layer_results.ring_cycles[ti][0]=mn/ITERATIONS;
 g_nam_a2_stream_layer_results.ring_cycles[ti][1]=total/(PROFILE_SAMPLES*ITERATIONS);
 g_nam_a2_stream_layer_results.ring_cycles[ti][2]=mx/ITERATIONS;
}
static void print_result(void){
 unsigned int i;printf("\nNAM A2 streaming-layer simulator test\n");
 printf("magic=0x%08lx build_id=0x%08lx version=%lu status=%lu checks=%lu\n",
  g_nam_a2_stream_layer_results.magic,g_nam_a2_stream_layer_results.build_id,
  g_nam_a2_stream_layer_results.version,g_nam_a2_stream_layer_results.status,
  g_nam_a2_stream_layer_results.checks_completed);
 printf("failure_taps=%lu dilation=%lu code=%lu frame=%lu channel=%lu expected=%.9g actual=%.9g\n",
  g_nam_a2_stream_layer_results.failure_taps,g_nam_a2_stream_layer_results.failure_dilation,
  g_nam_a2_stream_layer_results.failure_code,g_nam_a2_stream_layer_results.failure_frame,
  g_nam_a2_stream_layer_results.failure_channel,(double)g_nam_a2_stream_layer_results.failure_expected,
  (double)g_nam_a2_stream_layer_results.failure_actual);
 for(i=0;i<2;i++)printf("cycles C-layer taps=%u min=%lu avg=%lu max=%lu cycles/sample\n",i?15u:6u,
  g_nam_a2_stream_layer_results.cycles[i][0],g_nam_a2_stream_layer_results.cycles[i][1],g_nam_a2_stream_layer_results.cycles[i][2]);
 for(i=0;i<2;i++)printf("cycles ring-SIMD taps=%u min=%lu avg=%lu max=%lu cycles/call\n",i?15u:6u,
  g_nam_a2_stream_layer_results.ring_cycles[i][0],g_nam_a2_stream_layer_results.ring_cycles[i][1],g_nam_a2_stream_layer_results.ring_cycles[i][2]);
 printf("checksum=%.9g\n",(double)g_nam_a2_stream_layer_results.checksum);fflush(stdout);
}
int main(void){
 unsigned int i,j;g_nam_a2_stream_layer_results.magic=0;g_nam_a2_stream_layer_results.version=2;
 g_nam_a2_stream_layer_results.build_id=TARGET_BUILD_ID;g_nam_a2_stream_layer_results.status=1;
 g_nam_a2_stream_layer_results.checks_completed=0;g_nam_a2_stream_layer_results.failure_taps=0;
 g_nam_a2_stream_layer_results.failure_dilation=0;g_nam_a2_stream_layer_results.failure_code=0;
 g_nam_a2_stream_layer_results.failure_frame=0;g_nam_a2_stream_layer_results.failure_channel=0;
 g_nam_a2_stream_layer_results.failure_expected=0;g_nam_a2_stream_layer_results.failure_actual=0;
 g_nam_a2_stream_layer_results.checksum=0;for(i=0;i<2;i++)for(j=0;j<3;j++)g_nam_a2_stream_layer_results.cycles[i][j]=0;for(i=0;i<2;i++)for(j=0;j<3;j++)g_nam_a2_stream_layer_results.ring_cycles[i][j]=0;
 if(check_case(6,3)!=0)goto failed;if(check_case(15,13)!=0)goto failed;
 if(nam_a2_simd_pair_pack_weights(target_source_conv,target_pair_conv,6u)!=0)goto failed;
 profile(0,6,3);profile_ring(0,6,3);
 if(nam_a2_simd_pair_pack_weights(target_source_conv,target_pair_conv,15u)!=0)goto failed;
 profile(1,15,13);profile_ring(1,15,13);g_nam_a2_stream_layer_results.checksum=target_output[0]+target_output[7];
 g_nam_a2_stream_layer_results.status=2;g_nam_a2_stream_layer_results.magic=TARGET_MAGIC;
 print_result();puts("A2 streaming-layer target tests: PASS");return 0;
failed:g_nam_a2_stream_layer_results.status=3;g_nam_a2_stream_layer_results.magic=TARGET_MAGIC;
 print_result();puts("A2 streaming-layer target tests: FAIL");return 1;
}
