#include "smp.h"
#include "cpu.h"
#include "pool.h"
#include "uefi_boot.h"
#include "discovery.h"
extern unsigned char ap_start[],ap_end[],ap_cr3[],ap_stack[];
unsigned ap_index=1;
static Dot32 expected;
static int acpi_used;
int smp_uses_acpi(void){return acpi_used;}
static inline void out8(uint16_t p,uint8_t x){__asm__ volatile("outb %0,%1"::"a"(x),"Nd"(p));}
static inline uint8_t in8(uint16_t p){uint8_t x;__asm__ volatile("inb %1,%0":"=a"(x):"Nd"(p));return x;}
static inline void out16(uint16_t p,uint16_t x){__asm__ volatile("outw %0,%1"::"a"(x),"Nd"(p));}
static uint64_t rdmsr(unsigned i){uint32_t a,d;__asm__ volatile("rdmsr":"=a"(a),"=d"(d):"c"(i));return ((uint64_t)d<<32)|a;}
static void wait10ms(void){uint8_t old=in8(0x61);out8(0x61,old&~3);out8(0x43,0xb0);out8(0x42,0x9c);out8(0x42,0x2e);out8(0x61,(old&~2)|1);for(unsigned i=0;i<10000000&&!(in8(0x61)&0x20);i++)__asm__ volatile("pause");out8(0x61,old);}
static volatile uint32_t *const lapic=(volatile uint32_t*)0xfee00000;
static int idle(void){for(unsigned i=0;i<10000000;i++){if(!(lapic[0x300/4]&(1<<12)))return 1;__asm__ volatile("pause");}return 0;}
static int ipi(unsigned x){if(!idle())return 0;lapic[0x300/4]=x;return idle();}
static int ipi_to(uint8_t id,unsigned x){if(!idle())return 0;lapic[0x310/4]=(uint32_t)id<<24;lapic[0x300/4]=x;return idle();}
void ap_main(unsigned i){if(cpu_dot(1)==expected)pool_worker(i);for(;;)__asm__ volatile("cli; hlt");}
/* QEMU pc fw_cfg only; unsupported environments safely remain single core. */
unsigned smp_start(Dot32 dot){unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));if(cs&3)return 1; /* hosted harness */
    if(uefi_boot&&(!uefi_boot->ap_trampoline||!uefi_boot->ap_stacks||uefi_boot->cr3>0xffffffffu||uefi_boot->ap_stacks>0xffbfffffULL))return 1;
    out16(0x510,0);if(in8(0x511)!='Q'||in8(0x511)!='E'||in8(0x511)!='M'||in8(0x511)!='U')return 1;
    out16(0x510,5);unsigned n=in8(0x511);n|=(unsigned)in8(0x511)<<8;if(n<2||n>AI_MAX_CORES)return 1;
    unsigned a,b,c,d;cpuid(1,0,&a,&b,&c,&d);if(!(d&(1u<<9)))return 1;uint64_t base=rdmsr(0x1b);if((base&0xfffff000ull)!=0xfee00000ull||!(base&(1u<<11))||(base&(1u<<10)))return 1;
    /* UEFI QEMU must agree with the firmware MADT before any AP is sent an
       IPI. Physical machines remain excluded by the fw_cfg check above. */
    uint8_t targets[AI_MAX_CORES];unsigned target_count=0;
    if(uefi_boot){AcpiMadt m;if(!hardware_acpi_madt(&m)||m.enabled!=n)return 1;
        target_count=acpi_madt_targets(&m,b>>24,targets,AI_MAX_CORES);if(target_count!=n-1)return 1;}
    /* 0x200000..0x410000 stack area, below model start at 16 MiB. QEMU pc >=64 MiB. */
    size_t bytes=(size_t)(ap_end-ap_start);if(bytes>4096)return 1;for(size_t i=0;i<bytes;i++)((volatile unsigned char*)0x8000)[i]=ap_start[i];if(uefi_boot){*(volatile uint32_t*)(0x8000+(ap_cr3-ap_start))=(uint32_t)uefi_boot->cr3;*(volatile uint32_t*)(0x8000+(ap_stack-ap_start))=(uint32_t)uefi_boot->ap_stacks;}expected=dot;__atomic_thread_fence(__ATOMIC_SEQ_CST);
    lapic[0xf0/4]=0x1ff;
    if(uefi_boot){
        for(unsigned i=0;i<target_count;i++){
            if(!ipi_to(targets[i],0x0000c500))return 1;
            wait10ms();
            if(!ipi_to(targets[i],0x00008500))return 1;
            wait10ms();
            if(!ipi_to(targets[i],0x00000608))return 1;
            wait10ms();
            if(pool_ready()<i+1){if(!ipi_to(targets[i],0x00000608))return 1;wait10ms();}
            for(unsigned j=0;j<100&&pool_ready()<i+1;j++)wait10ms();
            if(pool_ready()!=i+1)return 1;
        }
        pool_enable(n);if(pool_count()==n)acpi_used=1;return pool_count();
    }
    if(!ipi(0x000cc500))return 1;
    wait10ms();
    if(!ipi(0x000c8500))return 1;
    wait10ms();
    if(!ipi(0x000c0608))return 1;
    wait10ms();
    if(pool_ready()<n-1){if(!ipi(0x000c0608))return 1;wait10ms();}
    for(unsigned i=0;i<100&&pool_ready()<n-1;i++)wait10ms();
    pool_enable(n);return pool_count();}
