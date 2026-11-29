#include "vmm.h"
#include "uefi_boot.h"
static Vmm heap;
#ifdef __aarch64__
extern uint64_t arm_l1[];
static void flush(void){__asm__ volatile("dsb ishst; tlbi vmalle1is; dsb ish; isb" ::: "memory");}
#else
static void flush(void){uintptr_t cr3;__asm__ volatile("mov %%cr3,%0; mov %0,%%cr3":"=&r"(cr3)::"memory");}
#endif
/* 1=actual kernel test passed, 0=failure, -1=hosted harness (no page tables). */
int kernel_heap_init(Pmm*p){
#ifdef __aarch64__
    if(!vmm_init(&heap,p,&arm_l1[VMM_BASE>>30],1,1,flush))return 0;
#else
    unsigned short cs;__asm__ volatile("mov %%cs,%0":"=r"(cs));if(cs&3)return -1;
    unsigned lo,hi;__asm__ volatile("rdmsr":"=a"(lo),"=d"(hi):"c"(0xc0000080));(void)hi;
    if(!vmm_init(&heap,p,(volatile uint64_t*)((uefi_boot?uefi_boot->pdpt:0x2000)+8*(VMM_BASE>>30)),0,!!(lo&(1<<11)),flush))return 0;
#endif
    if(vmm_selftest(&heap,1))return 1;
    heap.ready=0;return 0;
}
void *kmalloc(size_t n){return vmm_alloc(&heap,n);}
int kfree(void*p){return vmm_free(&heap,p);}
int kernel_heap_ready(void){return heap.ready;}
PmmStats kernel_heap_stats(void){return pmm_stats(&heap.virt);}
