#ifndef AICORE_VMM_H
#define AICORE_VMM_H
#include "pmm.h"
#define VMM_BASE 0x80000000ULL
#define VMM_SIZE (32ULL*1024*1024)
#define VMM_ADDR 0x0000fffffffff000ULL
/* One dedicated 1 GiB root slot, with a 32 MiB heap subrange. BSP only. */
typedef struct {
    Pmm *phys;
    Pmm virt;
    volatile uint64_t *root_slot;
    uint64_t table_flags, page_flags;
    void (*flush)(void);
    unsigned ready;
} Vmm;
int vmm_init(Vmm*,Pmm*,volatile uint64_t*,int arm,int nx,void (*flush)(void));
void *vmm_alloc(Vmm*,size_t bytes);
int vmm_free(Vmm*,void*);
uint64_t vmm_translate(const Vmm*,uintptr_t);
int vmm_selftest(Vmm*,int touch_alias);
int kernel_heap_init(Pmm*);
void *kmalloc(size_t);
int kfree(void*);
int kernel_heap_ready(void);
PmmStats kernel_heap_stats(void);
#endif
