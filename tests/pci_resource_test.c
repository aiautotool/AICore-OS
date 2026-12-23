#include "resource.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
 uint64_t base=0x55,size=0x77;
 assert(pci_memory_bar_decode(0xfebf0000u,~0u,&base)&&base==0xfebf0000ULL);
 assert(pci_memory_bar_decode(0x1234500cu,2,&base)&&base==0x212345000ULL);
 assert(pci_memory_bar_decode(4,1,&base)&&base==0x100000000ULL);
 assert(!pci_memory_bar_decode(0x1001,0,&base)); /* I/O BAR */
 assert(!pci_memory_bar_decode(0x1002,0,&base)); /* reserved */
 assert(!pci_memory_bar_decode(0x1006,0,&base));
 assert(!pci_memory_bar_decode(~0u,0,&base));
 assert(!pci_memory_bar_decode(0,0,&base));
 assert(!pci_memory_bar_decode(4,0,&base));
 assert(!pci_memory_bar_decode(0x1000,0,0));
 assert(base==0x100000000ULL);
 assert(pci_memory_bar_aperture(0xfebf0000u,0,0xffffc000u,0,&base,&size)&&base==0xfebf0000ULL&&size==0x4000);
 assert(pci_memory_bar_aperture(4,2,4,0xfffffffeu,&base,&size)&&base==0x200000000ULL&&size==0x200000000ULL);
 assert(pci_memory_bar_aperture(0x10004,1,0xffff0004u,~0u,&base,&size)&&size==0x10000);
 assert(!pci_memory_bar_aperture(0x1000,0,0xffffa000u,0,&base,&size)); /* noncontiguous */
 assert(!pci_memory_bar_aperture(0x1000,0,0xffffc000u,0,&base,&size)); /* unaligned */
 assert(!pci_memory_bar_aperture(0x1000,0,0xfffff004u,0,&base,&size)); /* type mismatch */
 assert(!pci_memory_bar_aperture(4,1,4,0,&base,&size)); /* unrepresentable size */
 assert(!pci_memory_bar_aperture(0xfffff004u,~0u,0xfffff004u,~0u,&base,&size)); /* end wraps */
 assert(!pci_memory_bar_aperture(0x1000,0,0xfffff000u,0,&base,&base));
 assert(!pci_memory_bar_aperture(0x1000,0,0xfffff000u,0,0,&size));
 assert(base==0x100010000ULL&&size==0x10000); /* failed calls leave outputs intact */
 /* Cover every power-of-two aperture with aligned bases, including above 4 GiB. */
 for(unsigned bit=4;bit<=31;bit++){
  uint32_t bytes=1u<<bit,mask=0u-bytes;uint64_t b=0,z=0;
  assert(pci_memory_bar_aperture(0x80000000u,0,mask,0,&b,&z));
  assert(b==0x80000000ULL&&z==bytes);
 }
 for(unsigned bit=4;bit<=62;bit++){
  uint64_t bytes=1ULL<<bit,mask=~(bytes-1),b=0,z=0;
  assert(pci_memory_bar_aperture((uint32_t)bytes|4u,(uint32_t)(bytes>>32),
                                (uint32_t)mask|4u,(uint32_t)(mask>>32),&b,&z));
  assert(b==bytes&&z==bytes);
 }
 XhciLayout x={0},saved;
 assert(xhci_layout_decode(0x4000,0x01000040,0x08000420,0x2000,0x1000,&x));
 assert(x.operational==0x40&&x.doorbell==0x2000&&x.runtime==0x1000&&x.slots==32&&x.ports==8&&x.interrupters==4);
 saved=x;
 assert(!xhci_layout_decode(0x2000,0x01000040,0x08000420,0x2000,0x1000,&x));
 assert(!xhci_layout_decode(0x4000,0x01000010,0x08000420,0x2000,0x1000,&x));
 assert(!xhci_layout_decode(0x4000,0x01000040,0x08000400,0x2000,0x1000,&x));
 assert(!xhci_layout_decode(0x4000,0x01000040,0x08000420,0x1000,0x1000,&x));
 assert(!xhci_layout_decode(0x4000,0x01000040,0x08000420,0x2001,0x1000,&x));
 assert(!xhci_layout_decode(0x4000,0x01000040,0x08000420,0x2000,0x1001,&x));
 assert(!xhci_layout_decode(0x4000,0x01000040,0x08000420,0x2000,0x1000,0));
 assert(!xhci_layout_decode(0x4000,0x01000040,0x08000420,0xfffffffcu,0x1000,&x));
 assert(!memcmp(&saved,&x,sizeof x));
 puts("PASS PCI BAR values, aperture bounds and xHCI register layout");return 0;
}
