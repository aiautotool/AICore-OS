#ifndef AICORE_UEFI_BOOT_H
#define AICORE_UEFI_BOOT_H
#include <stdint.h>
#define UEFI_MAGIC 0x31494645524f4341ULL
#define UEFI_LIMIT (128ULL<<30)
#define UEFI_KERNEL_BASE 0x2000000ULL
#define UEFI_KERNEL_END 0x2800000ULL
/* All pointers are physical/identity mapped. Firmware-owned model stays pinned. */
typedef struct {uint64_t magic,cr3,pdpt,map,map_bytes,desc_bytes,model,model_bytes,fb,fb_bytes,rsdp;uint32_t width,height,stride,pixel_format,network;uint64_t ap_trampoline,ap_stacks;} UefiBoot;
#ifndef __aarch64__
extern const UefiBoot *uefi_boot;
#endif
#endif
