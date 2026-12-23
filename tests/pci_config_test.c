#include "discovery.h"
#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>

/* Simulated single CF8/CFC register pair. Yield between address/data to make
 * cross-thread interleaving observable; no privileged hardware access occurs. */
static uint32_t selected,accesses,command=0x0002,status=0xa500;
static _Thread_local int simulated_if;
unsigned long pci_test_irq_save(void){unsigned long f=simulated_if?(1ul<<9):0;simulated_if=0;return f;}
void pci_test_irq_restore(unsigned long f){if(f&(1ul<<9))simulated_if=1;}
void pci_test_out32(uint16_t port,uint32_t value){
 assert(!simulated_if);accesses++;
 if(port==0xcf8){selected=value;sched_yield();return;}
 assert(port==0xcfc);
 if((selected&0xff)==4){command=value&0xffff;status&=~(value>>16);}
}
uint32_t pci_test_in32(uint16_t port){
 assert(!simulated_if&&port==0xcfc);accesses++;sched_yield();
 if(((selected>>16)&255)==255&&(selected&0xff)==0)return ~0u;
 if((selected&0xff)==4){if(((selected>>16)&255)==254)return ~0u;return (status<<16)|command;}
 return selected^0x13579bdfu;
}
void pci_test_out16(uint16_t port,uint16_t value){assert(!simulated_if&&port==0xcfc&&(selected&0xff)==4);accesses++;command=value;}
typedef struct {unsigned bus;int irq_on;} Thread;
static void *run(void *arg){
 Thread *t=arg;simulated_if=t->irq_on;
 for(unsigned i=0;i<20000;i++){
  unsigned dev=(i+t->bus)&31,fn=i&7,reg=(i&15)*4+16;
  uint32_t a=0x80000000u|(t->bus<<16)|(dev<<11)|(fn<<8)|reg;
  assert(pci_read32(t->bus,dev,fn,reg)==(a^0x13579bdfu));
  if(i%1000==0)assert(pci_update_command(t->bus,dev,fn,4,0));
  assert(simulated_if==t->irq_on);
 }
 return 0;
}
int main(void){
 pthread_t threads[6];Thread args[6];
 for(unsigned i=0;i<6;i++){args[i]=(Thread){i+1,(int)(i&1)};assert(!pthread_create(&threads[i],0,run,&args[i]));}
 for(unsigned i=0;i<6;i++)assert(!pthread_join(threads[i],0));
 simulated_if=1;assert(pci_update_command(1,2,0,5,2));
 assert(command==5&&status==0xa500&&simulated_if);
 simulated_if=0;assert(pci_update_command(1,2,0,2,4));
 assert(command==3&&status==0xa500&&!simulated_if);
 assert(!pci_update_command(255,0,0,4,0));assert(command==3&&status==0xa500);
 assert(!pci_update_command(254,0,0,4,0));assert(command==3&&status==0xa500);
 uint32_t before=accesses;
 assert(pci_read32(256,0,0,0)==~0u&&pci_read32(0,32,0,0)==~0u);
 assert(pci_read32(0,0,8,0)==~0u&&pci_read32(0,0,0,3)==~0u&&pci_read32(0,0,0,256)==~0u);
 pci_write32(0,32,0,0,0);assert(!pci_update_command(0,32,0,0,0));
 assert(accesses==before&&!simulated_if);
 puts("PASS PCI config serialization, IRQ state, invalid addresses and status preservation");return 0;
}
