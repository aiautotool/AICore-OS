#ifndef AICORE_DISCOVERY_H
#define AICORE_DISCOVERY_H
#include <stdint.h>
#include <stddef.h>
typedef struct { unsigned revision; uint64_t root; } AcpiInfo;
typedef struct { unsigned nodes, memory_nodes, cpu_nodes, pci_nodes; } FdtInfo;
typedef struct { unsigned pci_devices, storage, network, acpi, acpi_tables, fdt, fdt_nodes; } HardwareInfo;
int acpi_rsdp(const void*,size_t,AcpiInfo*);
int acpi_sdt(const void*,size_t,unsigned *length);
int fdt_scan(const void*,size_t,FdtInfo*);
void hardware_discover(void);
HardwareInfo hardware_info(void);
uint32_t pci_read32(unsigned bus,unsigned dev,unsigned fn,unsigned reg);
void pci_write32(unsigned bus,unsigned dev,unsigned fn,unsigned reg,uint32_t value);
int pci_find(uint16_t vendor,uint16_t device,unsigned *b,unsigned *d,unsigned *f);
/* Exact 24-bit PCI class code; xHCI = 0x0c0330. Read-only. */
int pci_find_class(uint32_t class_code,unsigned *b,unsigned *d,unsigned *f);
/* PCI network-other class is only a candidate, not proof of Wi-Fi. */
int pci_wireless_candidate(uint16_t *vendor,uint16_t *device);
/* Decode an already-read memory BAR pair without probing or writing PCI.
 * Returns a base only, not the aperture size or permission to map it. */
static inline int pci_memory_bar_decode(uint32_t lo,uint32_t hi,uint64_t *base){
    if(!base || lo==UINT32_MAX || (lo&1u))return 0;
    unsigned type=(lo>>1)&3u;
    if(type!=0 && type!=2)return 0;
    uint64_t addr=(uint64_t)(lo&~15u);
    if(type==2)addr|=(uint64_t)hi<<32;
    if(!addr)return 0;
    *base=addr;
    return 1;
}
#endif
