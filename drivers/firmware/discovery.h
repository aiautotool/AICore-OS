#ifndef AICORE_DISCOVERY_H
#define AICORE_DISCOVERY_H
#include <stdint.h>
#include <stddef.h>
typedef struct { unsigned revision; uint64_t root; } AcpiInfo;
typedef struct { unsigned nodes, memory_nodes, cpu_nodes, pci_nodes; } FdtInfo;
#define ACPI_MADT_MAX_CPUS 32u
typedef struct {uint32_t apic_id,uid,flags;unsigned x2apic;} AcpiCpu;
typedef struct {uint64_t lapic_address;unsigned enabled,online_capable,disabled,stored,truncated,x2apic_enabled;AcpiCpu cpu[ACPI_MADT_MAX_CPUS];} AcpiMadt;
typedef struct { unsigned pci_devices, storage, network, acpi, acpi_tables, fdt, fdt_nodes; unsigned usb_xhci_controllers; unsigned madt,acpi_enabled_cpus,acpi_online_capable_cpus,acpi_disabled_cpus,acpi_x2apic_cpus,acpi_madt_truncated; uint64_t acpi_lapic_address; } HardwareInfo;
int acpi_rsdp(const void*,size_t,AcpiInfo*);
int acpi_sdt(const void*,size_t,unsigned *length);
int acpi_madt(const void*,size_t,AcpiMadt*);
unsigned acpi_madt_targets(const AcpiMadt*,uint32_t bsp,uint8_t *targets,unsigned capacity);
int hardware_acpi_madt(AcpiMadt*);
int fdt_scan(const void*,size_t,FdtInfo*);
void hardware_discover(void);
HardwareInfo hardware_info(void);
uint32_t pci_read32(unsigned bus,unsigned dev,unsigned fn,unsigned reg);
void pci_write32(unsigned bus,unsigned dev,unsigned fn,unsigned reg,uint32_t value);
/* Atomic command-word update; never writes adjacent status W1C bits. */
int pci_update_command(unsigned bus,unsigned dev,unsigned fn,uint16_t set,uint16_t clear);
int pci_find(uint16_t vendor,uint16_t device,unsigned *b,unsigned *d,unsigned *f);
/* PCI network-other class is only a candidate, not proof of Wi-Fi. */
int pci_wireless_candidate(uint16_t *vendor,uint16_t *device);
#endif
