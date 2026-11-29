#ifndef AICORE_PHYSICAL_H
#define AICORE_PHYSICAL_H
#include "pmm.h"
#define RAM_LIMIT (128ULL<<30)
#define RAM_GIB (1ULL<<30)
#define HIGH_RAM (1ULL<<32)
/* QEMU virt memory discovery: validated single-bank FDT, or explicit launcher handoff. */
int fdt_ram(const void*,size_t,uint64_t*,uint64_t*);
int physical_init(Pmm*,uint64_t model_base);
int physical_probe(Pmm*);
uint64_t physical_model_end(void);
uint64_t physical_mapped_end(void);
uint64_t physical_high_test(void);
unsigned physical_source(void);
unsigned physical_capacity(void);
#endif
