/* Synthetic single-thread Q4_K benchmark; not end-to-end inference. */
#include "gguf.h"
#include "cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(void){
 enum{ROWS=128,COLS=1024,ITERS=200};size_t stride=COLS/256*144,bytes=ROWS*stride;
 unsigned char *data=malloc(bytes);float x[COLS],reference[ROWS],out[ROWS];Q8 quant[COLS/32];Q8K quantk[COLS/256];if(!data)return 1;
 unsigned seed=17;for(size_t i=0;i<bytes;i++){seed=seed*1664525u+1013904223u;data[i]=(unsigned char)(seed>>24);}
 for(size_t i=0;i<bytes;i+=144){data[i]=0x00;data[i+1]=0x24;data[i+2]=0x00;data[i+3]=0x24;}
 for(unsigned i=0;i<COLS;i++)x[i]=((int)(i%31)-15)*0.03125f;
 GgTensor t={data,12,COLS,ROWS,stride};
#ifdef __aarch64__
 Dot32 dot=dot_arm_neon;
#else
 Dot32 dot=cpu_dot(0);
#endif
 gguf_matvec_dispatch(&t,x,reference,dot);q8_quantize(x,quant,COLS);if(!gguf_q4k_q8_matvec(&t,quant,out,dot))return 2;
 float error=0;for(unsigned i=0;i<ROWS;i++){float e=reference[i]-out[i];if(e<0)e=-e;if(e>error)error=e;}
 if(!q8k_quantize(x,quantk,COLS)||!gguf_q4k_q8k_matvec(&t,quantk,out,dot))return 3;
 float error_k=0;for(unsigned i=0;i<ROWS;i++){float e=reference[i]-out[i];if(e<0)e=-e;if(e>error_k)error_k=e;}
 double times[3]={0};
 for(unsigned r=0;r<6;r++)for(unsigned order=0;order<3;order++){
  unsigned mode=(r+order)%3;double start=now();
  for(unsigned n=0;n<ITERS;n++){
   if(mode==0)gguf_matvec_dispatch(&t,x,out,dot);
   else if(mode==1){q8_quantize(x,quant,COLS);gguf_q4k_q8_matvec(&t,quant,out,dot);}
   else{if(!q8k_quantize(x,quantk,COLS)||!gguf_q4k_q8k_matvec(&t,quantk,out,dot))return 4;}
  }
  times[mode]+=now()-start;
 }
 printf("Q4_K %dx%d single-thread (quantization included): FP %.4f ms, Q8_0 %.4f ms (%.3fx; max abs error %.6f), Q8K %.4f ms (%.3fx; max abs error %.6f)\n",ROWS,COLS,times[0]*1000/(6*ITERS),times[1]*1000/(6*ITERS),times[0]/times[1],error,times[2]*1000/(6*ITERS),times[0]/times[2],error_k);
 free(data);return 0;
}
