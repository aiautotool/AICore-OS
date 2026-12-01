/* Hosted microbenchmark: same packed Q4_K projections and persistent worker pool. */
#include "gguf.h"
#include "cpu.h"
#include "host_pool.h"
#include <string.h>
int main(int argc,char **argv){
 unsigned workers=argc>1?(unsigned)atoi(argv[1]):1;host_pool(workers);
 enum {N=3,COLS=1024,REPEATS=200};unsigned rows[N]={1024,512,512};
 GgTensor t[N];const GgTensor *group[N];float *out[N],x[COLS];Q8 q[COLS/32];
 for(unsigned k=0;k<COLS;k++)x[k]=((int)(k%31)-15)*0.03125f;
 q8_quantize(x,q,COLS);
#ifdef __aarch64__
 Dot32 dot=dot_arm_neon; /* macOS does not expose EL1 registers to userspace. */
#else
 Dot32 dot=cpu_dot(0);
#endif
 for(unsigned i=0;i<N;i++){
  size_t stride=(COLS/256)*144,bytes=rows[i]*stride;unsigned char *data=malloc(bytes);out[i]=malloc(rows[i]*sizeof(float));if(!data||!out[i])return 1;
  unsigned seed=17+i;for(size_t j=0;j<bytes;j++){seed=seed*1664525u+1013904223u;data[j]=(unsigned char)(seed>>24);}
  for(size_t j=0;j<bytes;j+=144){data[j]=0;data[j+1]=0x3c;data[j+2]=0;data[j+3]=0x3c;}
  t[i]=(GgTensor){data,12,COLS,rows[i],stride};group[i]=&t[i];
 }
 gguf_set_parallel(pool_rows);double separate=0,combined=0;
 for(unsigned round=0;round<6;round++){
  for(unsigned mode=0;mode<2;mode++){unsigned grouped=(round+mode)&1;double start=host_now();
   for(unsigned r=0;r<REPEATS;r++)if(grouped)gguf_matvec_group(group,x,q,out,N,dot);else for(unsigned i=0;i<N;i++)gguf_matvec_dispatch(&t[i],x,out[i],dot);
   double elapsed=host_now()-start;if(grouped)combined+=elapsed;else separate+=elapsed;
  }
 }
 printf("workers=%u separate=%.3fms grouped=%.3fms ratio=%.3fx (Q4_K synthetic; hosted)\n",workers,separate*1000/(6*REPEATS),combined*1000/(6*REPEATS),separate/combined);
 return 0;
}
