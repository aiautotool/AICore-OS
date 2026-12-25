#include "platform.h"

int aic_platform_probe(AicPlatformInfo *info) {
    if (!info) return 0;
    info->name = "AICore Native";
    info->capabilities = AIC_PLATFORM_NATIVE | AIC_PLATFORM_CLOCK;
    return 1;
}

int aic_platform_monotonic_ms(uint64_t *value) {
    uint32_t lo, hi;
    if (!value) return 0;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    *value = ((uint64_t)hi << 32 | lo) / 1000000u;
    return 1;
}

int aic_platform_memory_bytes(uint64_t *total, uint64_t *available) {
    (void)total; (void)available;
    return 0; /* Native callers use rest_memory_stats, never host /proc. */
}
