#include "reservation.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#define N 12
static PciReservationSet registry;
static unsigned ready,start,finished,wins;
static int owners[N];
static void *contend(void *arg){
 unsigned i=(unsigned)(uintptr_t)arg;PciReservation h={0};
 __atomic_add_fetch(&ready,1,__ATOMIC_RELEASE);
 while(!__atomic_load_n(&start,__ATOMIC_ACQUIRE)){}
 int won=pci_reserve(&registry,3,5,0,&owners[i],&h);
 if(won)__atomic_add_fetch(&wins,1,__ATOMIC_RELAXED);
 __atomic_add_fetch(&finished,1,__ATOMIC_RELEASE);
 while(__atomic_load_n(&finished,__ATOMIC_ACQUIRE)!=N){}
 if(won){assert(pci_reservation_is_valid(&registry,&h,&owners[i]));assert(pci_reservation_cancel(&registry,&h,&owners[i]));}
 return 0;
}
int main(void){
 pthread_t th[N];for(unsigned i=0;i<N;i++)assert(!pthread_create(&th[i],0,contend,(void*)(uintptr_t)i));
 while(__atomic_load_n(&ready,__ATOMIC_ACQUIRE)!=N){}
 __atomic_store_n(&start,1,__ATOMIC_RELEASE);
 for(unsigned i=0;i<N;i++)assert(!pthread_join(th[i],0));
 assert(wins==1);
 PciReservation a={0},b={0},unchanged={&registry,77,3},copy=unchanged;int owner=0,other=0;PciReservationSet another={0};
 assert(pci_reserve(&registry,0,1,0,&owner,&a));
 assert(!pci_reserve(&registry,0,1,0,&other,&unchanged)&&unchanged.registry==copy.registry&&unchanged.generation==copy.generation&&unchanged.slot==copy.slot);
 assert(!pci_reservation_cancel(&registry,&a,&other));assert(!pci_reservation_is_valid(&another,&a,&owner));
 assert(pci_reservation_cancel(&registry,&a,&owner));assert(!pci_reservation_is_valid(&registry,&a,&owner));
 assert(pci_reserve(&registry,0,1,0,&owner,&b));assert(b.generation!=a.generation&&!pci_reservation_cancel(&registry,&a,&owner));
 assert(pci_reservation_cancel(&registry,&b,&owner));
 assert(!pci_reserve(&registry,256,0,0,&owner,&b));assert(!pci_reserve(&registry,0,32,0,&owner,&b));
 assert(!pci_reserve(&registry,0,0,8,&owner,&b));assert(!pci_reserve(&registry,0,0,0,0,&b));
 PciReservation all[PCI_RESERVATION_CAPACITY];
 for(unsigned i=0;i<PCI_RESERVATION_CAPACITY;i++)assert(pci_reserve(&registry,1,i,0,&owner,&all[i]));
 assert(!pci_reserve(&registry,2,0,0,&owner,&b));
 for(unsigned i=0;i<PCI_RESERVATION_CAPACITY;i++)assert(pci_reservation_cancel(&registry,&all[i],&owner));
 PciReservationSet exhausted={0};exhausted.next_generation=UINT64_MAX;
 assert(!pci_reserve(&exhausted,0,0,0,&owner,&b));
 puts("PASS software PCI reservations: contention, stale handles, limits and fail-closed overflow");return 0;
}
