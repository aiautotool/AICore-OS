#ifndef AICORE_PCI_RESOURCE_H
#define AICORE_PCI_RESOURCE_H
#include <stdint.h>

/* Pure validation of saved register values. These functions do not read,
 * probe or change PCI configuration and do not authorize an MMIO mapping. */
int pci_memory_bar_decode(uint32_t low,uint32_t high,uint64_t *base);
int pci_memory_bar_aperture(uint32_t low,uint32_t high,uint32_t mask_low,
                            uint32_t mask_high,uint64_t *base,uint64_t *size);
typedef struct {
 uint32_t operational,doorbell,runtime;
 unsigned slots,ports,interrupters;
} XhciLayout;
/* aperture must be independently verified from an exclusively owned BAR.
 * Validates values already copied from a trusted, bounded MMIO mapping. */
int xhci_layout_decode(uint64_t aperture,uint32_t cap,uint32_t hcs1,
                       uint32_t dboff,uint32_t rtsoff,XhciLayout *out);
#endif
