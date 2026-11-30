/* Compare serial and pooled GGUF matrix results for every supported type. */
#include "gguf.h"
#include "cpu.h"
#include "host_pool.h"
#include <string.h>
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
 return 0;
}
