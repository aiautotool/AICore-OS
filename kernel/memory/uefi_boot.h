#ifndef AICORE_UEFI_BOOT_H
#define AICORE_UEFI_BOOT_H
#include <stdint.h>
#define UEFI_MAGIC 0x31494645524f4341ULL
#define UEFI_LIMIT (128ULL<<30)
#define UEFI_KERNEL_BASE 0x2000000ULL
#define UEFI_KERNEL_END 0x2800000ULL
#define UEFI_CATALOG_CAP 24u
#define UEFI_NAME_CAP 96u
#define UEFI_CATALOG_VERSION 0x43415431u
#define UEFI_CATALOG_COMPLETE 1u
#define UEFI_CATALOG_PARTIAL 2u
typedef struct {uint64_t bytes;uint32_t directory;char name[UEFI_NAME_CAP];} UefiCatalogEntry;
/* All pointers are physical/identity mapped. Firmware-owned model stays pinned. */
typedef struct {uint64_t magic,cr3,pdpt,map,map_bytes,desc_bytes,model,model_bytes,fb,fb_bytes,rsdp;uint32_t width,height,stride,pixel_format,network;uint64_t ap_trampoline,ap_stacks;uint32_t catalog_version,catalog_state,catalog_count;UefiCatalogEntry catalog[UEFI_CATALOG_CAP];} UefiBoot;
_Static_assert(sizeof(UefiBoot)<=4096,"UEFI handoff must fit its owned page");
#ifndef __aarch64__
extern const UefiBoot *uefi_boot;
#endif
#endif
