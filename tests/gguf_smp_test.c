/* Compare serial and pooled GGUF matrix results for every supported type. */
#include "gguf.h"
#include "cpu.h"
#include "host_pool.h"
#include <string.h>
static unsigned submissions;
static void counted_pool(size_t rows,PoolRowsFn fn,void *ctx){submissions++;pool_rows(rows,fn,ctx);}
int main(int argc,char **argv){
 unsigned workers=argc>1?(unsigned)atoi(argv[1]):1;host_pool(workers);
 const unsigned types[]={0,1,8,12,13,14};const unsigned sizes[]={4,2,34,144,176,210};
 for(unsigned t=0;t<6;t++){
  unsigned block=types[t]<2?1:types[t]==8?32:256,cols=1024,rows=131;
  size_t stride=(cols/block)*sizes[t],bytes=rows*stride;
  unsigned char *data=malloc(bytes);float *x=malloc(cols*sizeof(float)),*a=malloc(rows*sizeof(float)),*b=malloc(rows*sizeof(float));if(!data||!x||!a||!b)return 1;
  unsigned seed=17;for(size_t i=0;i<bytes;i++){seed=seed*1664525u+1013904223u;data[i]=(unsigned char)(seed>>24);}
  for(unsigned i=0;i<cols;i++)x[i]=((int)(i%31)-15)*0.03125f;
  if(types[t]==0){for(size_t i=0;i<bytes;i+=4){data[i]=0;data[i+1]=0;data[i+2]=0;data[i+3]=0x3f;}}
  else for(size_t i=0;i<bytes;i+=sizes[t]){unsigned off=types[t]==14?208:0;data[i+off]=0;data[i+off+1]=0x3c;if(types[t]==12||types[t]==13){data[i+2]=0;data[i+3]=0x3c;}}
  GgTensor tensor={data,types[t],cols,rows,stride};Dot32 dot=cpu_dot(0);gguf_set_parallel(0);gguf_matvec_dispatch(&tensor,x,a,dot);gguf_set_parallel(pool_rows);
  for(unsigned n=0;n<25;n++){gguf_matvec_dispatch(&tensor,x,b,dot);if(memcmp(a,b,rows*sizeof(float))){fprintf(stderr,"mismatch type=%u workers=%u iteration=%u\n",types[t],workers,n);return 2;}}
  printf("PASS type=%u workers=%u exact rows=%u\n",types[t],workers,rows);free(data);free(x);free(a);free(b);
 }
 /* Uneven grouped projections cross worker and tensor boundaries. */
 {
  enum {N=4,COLS=1024};const unsigned types[N]={12,8,13,14},sizes[N]={144,34,176,210},row_counts[N]={131,33,67,5};
  GgTensor tensors[N];const GgTensor *group[N];float *ref[N],*out[N],x[COLS];Q8 quant[COLS/32];
  for(unsigned i=0;i<COLS;i++)x[i]=((int)(i%31)-15)*0.03125f;
  q8_quantize(x,quant,COLS);Dot32 dot=cpu_dot(0);
  for(unsigned i=0;i<N;i++){
   unsigned block=types[i]==8?32:256;size_t stride=(COLS/block)*sizes[i],bytes=row_counts[i]*stride;
   unsigned char *data=malloc(bytes);ref[i]=malloc(row_counts[i]*sizeof(float));out[i]=malloc(row_counts[i]*sizeof(float));if(!data||!ref[i]||!out[i])return 3;
   unsigned seed=17+i;for(size_t j=0;j<bytes;j++){seed=seed*1664525u+1013904223u;data[j]=(unsigned char)(seed>>24);}
   for(size_t j=0;j<bytes;j+=sizes[i]){unsigned off=types[i]==14?208:0;data[j+off]=0;data[j+off+1]=0x3c;if(types[i]==12||types[i]==13){data[j+2]=0;data[j+3]=0x3c;}}
   tensors[i]=(GgTensor){data,types[i],COLS,row_counts[i],stride};group[i]=&tensors[i];
   if(types[i]==8)q8_matvec_local((const Q8*)data,quant,ref[i],row_counts[i],COLS,dot);
   else{gguf_set_parallel(0);gguf_matvec_dispatch(&tensors[i],x,ref[i],dot);}
  }
  gguf_set_parallel(counted_pool);submissions=0;
  for(unsigned iter=0;iter<25;iter++){
   gguf_matvec_group(group,x,quant,out,N,dot);
   for(unsigned i=0;i<N;i++)if(memcmp(ref[i],out[i],row_counts[i]*sizeof(float))){fprintf(stderr,"group mismatch type=%u workers=%u iteration=%u\n",types[i],workers,iter);return 4;}
  }
  if(submissions!=25){fprintf(stderr,"wrong number of grouped jobs: %u\n",submissions);return 5;}
  printf("PASS mixed grouped projections workers=%u exact; one submission per group\n",workers);
  for(unsigned i=0;i<N;i++){free((void*)tensors[i].data);free(ref[i]);free(out[i]);}
 }
 return 0;
}
