#ifndef AICORE_PLATFORM_H
#define AICORE_PLATFORM_H

#include <stdint.h>

enum {
    AIC_PLATFORM_NATIVE = 1u << 0,
    AIC_PLATFORM_LINUX = 1u << 1,
    AIC_PLATFORM_CLOCK = 1u << 2,
    AIC_PLATFORM_MEMORY = 1u << 3,
};

typedef struct {
    const char *name;
    uint32_t capabilities;
} AicPlatformInfo;

/* Platform-neutral contract used by the common agent/runtime layer. */
int aic_platform_probe(AicPlatformInfo *info);
int aic_platform_monotonic_ms(uint64_t *value);
int aic_platform_memory_bytes(uint64_t *total, uint64_t *available);

#endif
