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
/* Word-only Command write; preserves adjacent Status W1C bits. */
void pci_write_command(unsigned bus,unsigned dev,unsigned fn,uint16_t command);
/* Only for an exclusively owned, quiesced, unbound endpoint. On failure
 * outputs are unchanged; if BAR restoration fails decoding stays disabled.
 * Caller must not bind or enable DMA after failure. ARM64 unsupported. */
int pci_probe_owned_bar0(unsigned bus,unsigned dev,unsigned fn,uint64_t *base,uint64_t *size);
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
/* Interpret a saved memory BAR and its sizing readback. Caller must obtain
 * masks with decoding and bus mastering disabled, restore configuration,
 * and establish exclusive ownership. This helper performs no PCI writes. */
static inline int pci_memory_bar_aperture(uint32_t lo,uint32_t hi,uint32_t mask_lo,uint32_t mask_hi,uint64_t *base,uint64_t *size){
    uint64_t addr;
    if(!base || !size || base==size || !pci_memory_bar_decode(lo,hi,&addr))return 0;
    if((mask_lo&15u)!=(lo&15u))return 0;
    unsigned wide=((lo>>1)&3u)==2;
    uint64_t mask=(uint64_t)(mask_lo&~15u);
    if(wide)mask|=(uint64_t)mask_hi<<32;
    else mask|=0xffffffff00000000ull;
    uint64_t n=~mask+1;
    if(!n || n<16 || (n&(n-1)) || (addr&(n-1)) ||
       mask!=~(n-1) || addr>UINT64_MAX-(n-1))return 0;
    if(!wide && (n>0x100000000ull || addr+n>0x100000000ull))return 0;
    *base=addr;*size=n;return 1;
}
/* Decode xHCI register layout from capability values already read by a
 * trusted MMIO mapper. No register access, DMA or controller writes here.
 * Aperture must come from verified PCI resource sizing, not a guessed size. */
typedef struct { uint32_t operational, doorbell, runtime; unsigned slots, ports, interrupters; } XhciLayout;
static inline int xhci_layout_decode(uint64_t aperture,uint32_t cap,uint32_t hcs1,uint32_t dboff,uint32_t rtsoff,XhciLayout *out){
    unsigned op=cap&255u, slots=hcs1&255u, ports=hcs1>>24, intr=(hcs1>>8)&2047u;
    uint32_t db=dboff&~3u, rt=rtsoff&~31u;
    uint64_t op_end=(uint64_t)op+0x400u+16u*ports;
    uint64_t db_end=(uint64_t)db+4u*(slots+1u);
    uint64_t rt_end=(uint64_t)rt+0x20u+32u*intr;
    if(!out || op<0x20u || (op&3u) || !slots || !ports || !intr ||
       cap==UINT32_MAX || hcs1==UINT32_MAX || (dboff&3u) || (rtsoff&31u) ||
       db<op_end || rt<op_end || op_end>aperture || db_end>aperture || rt_end>aperture ||
       ((uint64_t)db<rt_end && (uint64_t)rt<db_end))return 0;
    *out=(XhciLayout){op,db,rt,slots,ports,intr};
    return 1;
}
#endif
