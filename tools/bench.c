#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cpu.h"
#define R 2048
#define C 1024
#define N 80
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static double run(const char *name,Dot32 dot,Q8*w,Q8*x,float*y,float*ref){if(!q8_selftest(dot)){printf("FAIL %s selftest\n",name);exit(1);}q8_matvec(w,x,y,R,C,dot);if(memcmp(y,ref,R*sizeof(float))){printf("FAIL %s matrix not bit-exact\n",name);exit(1);}double best=1e9;for(int round=0;round<3;round++){double start=now();for(int i=0;i<N;i++)q8_matvec(w,x,y,R,C,dot);double t=now()-start;if(t<best)best=t;}printf("PASS %-8s bit-exact | %.3f ms/matvec | %.2f G MAC/s\n",name,best*1000/N,(double)R*C*N/best/1e9);return best;}
int main(void){Q8*w=malloc((size_t)R*C/32*sizeof(Q8)),*x=malloc(C/32*sizeof(Q8));float *y=malloc(R*sizeof(float)),*ref=malloc(R*sizeof(float));if(!w||!x||!y||!ref)return 1;unsigned r=71;for(size_t j=0;j<(size_t)R*C/32;j++){w[j].scale=(uint16_t)(0x2400+(j%700));for(int i=0;i<32;i++){r=r*1664525u+1013904223u;w[j].v[i]=(int8_t)(r>>24);}}float z[C];for(int i=0;i<C;i++){r=r*1664525u+1013904223u;z[i]=(float)(int8_t)(r>>24)/64;}q8_quantize(z,x,C);q8_matvec(w,x,ref,R,C,dot_scalar);printf("Single-thread synthetic Q8 matvec %dx%d; best of 3 x %d iterations\n",R,C,N);double base=run("scalar",dot_scalar,w,x,y,ref);Dot32 best=cpu_dot(0);if(best==dot_avx2||best==dot_vnni){double t=run("AVX2",dot_avx2,w,x,y,ref);printf("AVX2 / scalar: %.2fx\n",base/t);}if(best==dot_vnni){double t=run("AVX-VNNI",dot_vnni,w,x,y,ref);printf("AVX-VNNI / scalar: %.2fx\n",base/t);}free(w);free(x);free(y);free(ref);return 0;}
