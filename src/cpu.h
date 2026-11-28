#ifndef AICORE_CPU_H
#define AICORE_CPU_H
#include "q8.h"
static inline void cpuid(unsigned leaf,unsigned sub,unsigned *a,unsigned*b,unsigned*c,unsigned*d){__asm__ volatile("cpuid":"=a"(*a),"=b"(*b),"=c"(*c),"=d"(*d):"a"(leaf),"c"(sub));}
static inline Dot32 cpu_dot(int bare){unsigned a,b,c,d,max;cpuid(0,0,&max,&b,&c,&d);if(max<7)return dot_scalar;cpuid(1,0,&a,&b,&c,&d);if((c&((1u<<26)|(1u<<28)))!=((1u<<26)|(1u<<28)))return dot_scalar;
    if(bare){unsigned long cr4;__asm__ volatile("mov %%cr4,%0":"=r"(cr4));cr4|=1ul<<18;__asm__ volatile("mov %0,%%cr4"::"r"(cr4):"memory");__asm__ volatile("xsetbv"::"a"(7u),"d"(0u),"c"(0u):"memory");}else if(!(c&(1u<<27)))return dot_scalar;
    __asm__ volatile("xgetbv":"=a"(a),"=d"(d):"c"(0u));if((a&6)!=6)return dot_scalar;
    cpuid(7,0,&a,&b,&c,&d);if(!(b&(1u<<5)))return dot_scalar;unsigned submax=a;if(submax>=1){cpuid(7,1,&a,&b,&c,&d);if(a&(1u<<4))return dot_vnni;}return dot_avx2;
}
#endif
