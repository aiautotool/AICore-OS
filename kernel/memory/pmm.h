#ifndef AICORE_PMM_H
#define AICORE_PMM_H
#include <stdint.h>
#include <stddef.h>
#define PMM_PAGE 4096ULL
#define PMM_MAX_RANGES 128u
typedef struct { uint64_t base, length; unsigned usable; } PmmRegion;
typedef struct { uint64_t base, end; unsigned used; } PmmRange;
typedef struct { PmmRange *r; unsigned n, capacity; uint64_t usable; PmmRange initial[PMM_MAX_RANGES]; } Pmm;
typedef struct { uint64_t usable, reserved, free, allocated; } PmmStats;
/* Page-aligned, bounded identity-mapped window. BSP-owned, no IRQ/AP callers. */
int pmm_init(Pmm *, const PmmRegion *, unsigned, uint64_t lo, uint64_t hi);
int pmm_reserve(Pmm *, uint64_t base, uint64_t length);
int pmm_expand(Pmm *, PmmRange *, unsigned capacity);
uint64_t pmm_alloc_between(Pmm *, uint64_t pages, uint64_t lo, uint64_t hi);
uint64_t pmm_alloc(Pmm *, uint64_t pages);
int pmm_free(Pmm *, uint64_t base, uint64_t pages);
PmmStats pmm_stats(const Pmm *);
int pmm_selftest(Pmm *);
PmmStats rest_memory_stats(void);
int rest_memory_ok(void);
#endif
