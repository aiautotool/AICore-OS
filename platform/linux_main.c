#include "platform.h"
#include <stdio.h>

int main(void) {
    AicPlatformInfo info; uint64_t now = 0, total = 0, available = 0;
    if (!aic_platform_probe(&info) || !info.name || !aic_platform_monotonic_ms(&now)) return 1;
    printf("platform=%s capabilities=0x%x monotonic_ms=%llu\n", info.name,
           info.capabilities, (unsigned long long)now);
    if (!aic_platform_memory_bytes(&total, &available)) {
        puts("memory=unavailable (requires Linux /proc/meminfo)");
        return 0;
    }
    printf("memory_total=%llu memory_available=%llu\n",
           (unsigned long long)total, (unsigned long long)available);
    return total >= available && available != 0 ? 0 : 3;
}
