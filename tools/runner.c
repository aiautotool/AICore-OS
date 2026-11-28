/* Host-only bring-up tool, accepts token IDs, not text. */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "qwen.h"
#include "cpu.h"
#include "host_pool.h"
static void die(const char*s){fprintf(stderr,"%s\n",s);exit(1);}
static unsigned number(const char*s){char*e;errno=0;unsigned long n=strtoul(s,&e,10);if(errno||*e||e==s||n>0xffffffffu)die("Invalid number");return (unsigned)n;}
int main(int argc,char**argv){const char *nt=getenv("AICORE_THREADS");host_pool(nt?number(nt):1);if(argc<5)die("usage: qwen-run MODEL CONTEXT GENERATE TOKEN_ID...");unsigned cap=number(argv[2]),gen=number(argv[3]);if(!cap||gen>cap||(unsigned)(argc-4)>cap-gen)die("Context too small");FILE*f=fopen(argv[1],"rb");if(!f)die("Open failed");if(fseek(f,0,SEEK_END))die("Seek failed");long z=ftell(f);if(z<=0||fseek(f,0,SEEK_SET))die("Invalid file");void*b=malloc((size_t)z);if(!b||fread(b,1,(size_t)z,f)!=(size_t)z)die("Read failed");fclose(f);QWModel m;if(!qw_open(&m,b,(size_t)z))die("Invalid AQW model");size_t n=qw_workspace(&m,cap);void*w=n?malloc(n):NULL;float*l=malloc((size_t)m.c.vocab*sizeof(float));QWState s;Dot32 dot=cpu_dot(0);if(!w||!l||!qw_init(&s,&m,cap,w,n,dot))die("Workspace failed");double t=host_now();for(int i=4;i<argc;i++)if(!qw_step(&s,number(argv[i]),i+1==argc?l:NULL))die("Invalid prompt token");double pre=host_now()-t;t=host_now();for(unsigned i=0;i<gen;i++){unsigned best=0;for(unsigned j=1;j<m.c.vocab;j++)if(l[j]>l[best])best=j;printf("%u%s",best,i+1==gen?"\n":" ");if(i+1<gen&&!qw_step(&s,best,l))die("Context exhausted");}double dec=host_now()-t;fprintf(stderr,"workers=%u prefill_s=%.9f decode_s=%.9f prefill_tok_s=%.3f decode_tok_s=%.3f\n",pool_count(),pre,dec,(argc-4)/pre,gen>1?(gen-1)/dec:0.0);free(l);free(w);free(b);return 0;}
