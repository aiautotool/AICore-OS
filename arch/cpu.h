#ifndef AICORE_CPU_H
#define AICORE_CPU_H
#include "q8.h"
#ifdef __aarch64__
static inline Dot32 cpu_dot(int bare){(void)bare;uint64_t f;__asm__ volatile("mrs %0,id_aa64isar0_el1":"=r"(f));return ((f>>44)&15)?dot_arm_dp:dot_arm_neon;}
#else
static inline void cpuid(unsigned leaf,unsigned sub,unsigned *a,unsigned*b,unsigned*c,unsigned*d){__asm__ volatile("cpuid":"=a"(*a),"=b"(*b),"=c"(*c),"=d"(*d):"a"(leaf),"c"(sub));}
static inline Dot32 cpu_dot(int bare){unsigned a,b,c,d,max;cpuid(0,0,&max,&b,&c,&d);if(max<7)return dot_scalar;cpuid(1,0,&a,&b,&c,&d);if((c&((1u<<26)|(1u<<28)))!=((1u<<26)|(1u<<28)))return dot_scalar;
    if(bare){unsigned long cr4;__asm__ volatile("mov %%cr4,%0":"=r"(cr4));cr4|=1ul<<18;__asm__ volatile("mov %0,%%cr4"::"r"(cr4):"memory");unsigned xcr=7;cpuid(7,0,&a,&b,&c,&d);if((b&((1u<<16)|(1u<<30)))==((1u<<16)|(1u<<30))){cpuid(0xd,0,&a,&b,&c,&d);if((a&0xe7)==0xe7)xcr=0xe7;}__asm__ volatile("xsetbv"::"a"(xcr),"d"(0u),"c"(0u):"memory");}else if(!(c&(1u<<27)))return dot_scalar;
    __asm__ volatile("xgetbv":"=a"(a),"=d"(d):"c"(0u));if((a&6)!=6)return dot_scalar;
    cpuid(7,0,&a,&b,&c,&d);if(!(b&(1u<<5)))return dot_scalar;unsigned submax=a;if(submax>=1){cpuid(7,1,&a,&b,&c,&d);if(a&(1u<<4))return dot_vnni;}return dot_avx2;
}
#endif
#endif
