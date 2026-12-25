#define _POSIX_C_SOURCE 200809L
#include "platform.h"
#include <stdio.h>
#include <time.h>

int aic_platform_probe(AicPlatformInfo *info) {
    if (!info) return 0;
    info->name = "AICore Linux";
    info->capabilities = AIC_PLATFORM_LINUX | AIC_PLATFORM_CLOCK | AIC_PLATFORM_MEMORY;
    return 1;
}

int aic_platform_monotonic_ms(uint64_t *value) {
    struct timespec ts;
    if (!value || clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    *value = (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
    return 1;
}

int aic_platform_memory_bytes(uint64_t *total, uint64_t *available) {
    FILE *f; char line[128], key[32]; unsigned long long kb;
    uint64_t t = 0, a = 0;
    if (!total || !available || !(f = fopen("/proc/meminfo", "r"))) return 0;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%31[^:] : %llu kB", key, &kb) != 2) continue;
        if (key[0] == 'M' && key[1] == 'e' && key[2] == 'm' && key[3] == 'T') t = kb * 1024u;
        if (key[0] == 'M' && key[1] == 'e' && key[2] == 'm' && key[3] == 'A') a = kb * 1024u;
    }
    fclose(f); *total = t; *available = a;
    return t != 0;
}
