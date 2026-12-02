#ifndef AICORE_PCI_RESERVATION_H
#define AICORE_PCI_RESERVATION_H
#include <stdint.h>

/* Software-only reservation registry. A reservation does NOT authorize
 * config writes, BAR probing, MMIO, DMA, binding or access to hardware.
 * Use a zero-initialized registry and never reset it while in use. Operations
 * must not run recursively, in interrupt/NMI context, or after hardware I/O.
 * No hotplug, device quiescence, resource tracking, or isolation is provided. */
#define PCI_RESERVATION_CAPACITY 32u
typedef struct {uint64_t generation;const void *owner;uint8_t bus,dev,fn,active;} PciReservationEntry;
typedef struct {unsigned lock;uint64_t next_generation;PciReservationEntry entry[PCI_RESERVATION_CAPACITY];} PciReservationSet;
typedef struct {const PciReservationSet *registry;uint64_t generation;unsigned slot;} PciReservation;
/* owner is a stable non-NULL identity, not a security principal. The output
 * is unchanged on failure. Calls are safe across CPUs in thread context. */
int pci_reserve(PciReservationSet*,unsigned bus,unsigned dev,unsigned fn,const void *owner,PciReservation*);
int pci_reservation_is_valid(PciReservationSet*,const PciReservation*,const void *owner);
/* Cancel only a reservation that has never been used to access hardware. */
int pci_reservation_cancel(PciReservationSet*,const PciReservation*,const void *owner);
#endif
