#include "../smp.h"
#include "pool.h"
#include "../cpu.h"
#include "platform.h"
extern void arm_ap_entry(void);
static Dot32 expected;
static long cpu_on(unsigned i){register uint64_t a __asm__("x0")=0xc4000003u;register uint64_t b __asm__("x1")=i;register uint64_t c __asm__("x2")=(uintptr_t)arm_ap_entry;register uint64_t d __asm__("x3")=i;__asm__ volatile("hvc #0":"+r"(a),"+r"(b),"+r"(c),"+r"(d)::"memory","cc");return (long)a;}
void arm_ap_main(unsigned i){if(cpu_dot(1)==expected)pool_worker(i);for(;;)__asm__ volatile("wfe");}
unsigned smp_start(Dot32 dot){unsigned n=arm_config_ok()?arm_config(2):1;if(n<2||n>8)return 1;expected=dot;__asm__ volatile("dsb sy" ::: "memory");for(unsigned i=1;i<n;i++)if(cpu_on(i)!=0)return 1;uint64_t start=arm_ticks(),limit=arm_frequency()*2;while(pool_ready()<n-1 && arm_ticks()-start<limit)arm_yield();pool_enable(n);return pool_count();}

int smp_uses_acpi(void){return 0;}
