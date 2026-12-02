#include "reservation.h"
static void lock(PciReservationSet*s){
 while(__atomic_exchange_n(&s->lock,1,__ATOMIC_ACQUIRE)){
  while(__atomic_load_n(&s->lock,__ATOMIC_RELAXED)){
#if defined(__aarch64__)
   __asm__ volatile("yield");
#elif defined(__x86_64__)
   __asm__ volatile("pause");
#endif
  }
 }
}
static void unlock(PciReservationSet*s){__atomic_store_n(&s->lock,0,__ATOMIC_RELEASE);}
static int matches(PciReservationSet*s,const PciReservation*h,const void*owner){
 if(!h||!owner||h->registry!=s||h->slot>=PCI_RESERVATION_CAPACITY||!h->generation)return 0;
 PciReservationEntry*e=&s->entry[h->slot];
 return e->active&&e->owner==owner&&e->generation==h->generation;
}
int pci_reserve(PciReservationSet*s,unsigned bus,unsigned dev,unsigned fn,const void*owner,PciReservation*out){
 if(!s||!owner||!out||bus>255||dev>31||fn>7)return 0;
 lock(s);unsigned free_slot=PCI_RESERVATION_CAPACITY;
 for(unsigned i=0;i<PCI_RESERVATION_CAPACITY;i++){
  PciReservationEntry*e=&s->entry[i];
  if(e->active&&e->bus==bus&&e->dev==dev&&e->fn==fn){unlock(s);return 0;}
  if(!e->active&&free_slot==PCI_RESERVATION_CAPACITY)free_slot=i;
 }
 if(free_slot==PCI_RESERVATION_CAPACITY||s->next_generation==UINT64_MAX){unlock(s);return 0;}
 uint64_t generation=++s->next_generation;
 s->entry[free_slot]=(PciReservationEntry){generation,owner,(uint8_t)bus,(uint8_t)dev,(uint8_t)fn,1};
 *out=(PciReservation){s,generation,free_slot};unlock(s);return 1;
}
int pci_reservation_is_valid(PciReservationSet*s,const PciReservation*h,const void*owner){
 if(!s)return 0;
 lock(s);int ok=matches(s,h,owner);unlock(s);return ok;
}
int pci_reservation_cancel(PciReservationSet*s,const PciReservation*h,const void*owner){
 if(!s)return 0;
 lock(s);int ok=matches(s,h,owner);if(ok)s->entry[h->slot].active=0;unlock(s);return ok;
}
