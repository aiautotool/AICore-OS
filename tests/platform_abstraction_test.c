#include "../platform/platform.h"
#include <stdio.h>

int main(void) {
    AicPlatformInfo info; uint64_t first = 0, second = 0, total = 0, available = 0;
    if (!aic_platform_probe(&info) || !info.name || !info.capabilities) return 1;
    if (!aic_platform_monotonic_ms(&first) || !aic_platform_monotonic_ms(&second) || second < first) return 2;
    if ((info.capabilities & AIC_PLATFORM_LINUX) && aic_platform_memory_bytes(&total, &available) &&
        (total < available || available == 0)) return 3;
    puts("PASS platform abstraction contract");
    return 0;
}
