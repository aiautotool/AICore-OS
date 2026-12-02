#include "discovery.h"
#include "uefi_boot.h"
#ifdef __aarch64__
uint32_t pci_read32(unsigned b,unsigned d,unsigned f,unsigned r){(void)b;(void)d;(void)f;(void)r;return ~0u;}
void pci_write32(unsigned b,unsigned d,unsigned f,unsigned r,uint32_t v){(void)b;(void)d;(void)f;(void)r;(void)v;}
void pci_write_command(unsigned b,unsigned d,unsigned f,uint16_t command){(void)b;(void)d;(void)f;(void)command;}
int pci_probe_owned_bar0(unsigned b,unsigned d,unsigned f,uint64_t *base,uint64_t *size){(void)b;(void)d;(void)f;(void)base;(void)size;return 0;}
#else
/* CF8/CFC is a shared address/data pair. Serialize across CPUs and
 * mask local interrupts to prevent reentrant configuration access. */
static unsigned config_lock;
static unsigned long config_acquire(void){
 unsigned long flags;
 __asm__ volatile("pushfq; popq %0; cli":"=r"(flags)::"memory");
 while(__atomic_exchange_n(&config_lock,1,__ATOMIC_ACQUIRE))
  while(__atomic_load_n(&config_lock,__ATOMIC_RELAXED))__asm__ volatile("pause");
 return flags;
}
static void config_release(unsigned long flags){
 __atomic_store_n(&config_lock,0,__ATOMIC_RELEASE);
 if(flags&(1ul<<9))__asm__ volatile("sti":::"memory");
}
static void out(uint16_t p,uint32_t v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p):"memory");}
/* Caller owns config_lock. A word write to CFC preserves the adjacent
 * PCI Status register (including write-one-to-clear bits). */
static void config_write_command_locked(unsigned b,unsigned d,unsigned f,uint16_t command){
 out(0xcf8,0x80000000u|(b<<16)|(d<<11)|(f<<8)|4u);
 __asm__ volatile("outw %0,%1"::"a"(command),"Nd"((uint16_t)0xcfc):"memory");
}
void pci_write_command(unsigned b,unsigned d,unsigned f,uint16_t command){
 if(b>255||d>31||f>7)return;
 unsigned long flags=config_acquire();
 config_write_command_locked(b,d,f,command);
 config_release(flags);
}

/* Caller must own a quiesced, unbound endpoint. Probe BAR0 only:
 * never probe a bridge or the upper half of another BAR. */
static uint32_t config_read_locked(unsigned b,unsigned d,unsigned f,unsigned r){
 out(0xcf8,0x80000000u|(b<<16)|(d<<11)|(f<<8)|r);
 uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"((uint16_t)0xcfc):"memory");return v;
}
static void config_write_locked(unsigned b,unsigned d,unsigned f,unsigned r,uint32_t v){
 out(0xcf8,0x80000000u|(b<<16)|(d<<11)|(f<<8)|r);out(0xcfc,v);
}
int pci_probe_owned_bar0(unsigned b,unsigned d,unsigned f,uint64_t *base,uint64_t *size){
 if(b>255||d>31||f>7||!base||!size||base==size)return 0;
 unsigned long flags=config_acquire();
 int ok=0;
 if((config_read_locked(b,d,f,0)&0xffffu)==0xffffu ||
    ((config_read_locked(b,d,f,0xc)>>16)&0x7fu)!=0)goto done;
 uint16_t command=(uint16_t)config_read_locked(b,d,f,4);
 /* Refuse active DMA rather than attempting to quiesce an unknown driver. */
 if(command&4u)goto done;
 uint32_t lo=config_read_locked(b,d,f,0x10),hi=0;
 unsigned wide=((lo>>1)&3u)==2;
 if(wide)hi=config_read_locked(b,d,f,0x14);
 uint64_t addr;
 if(!pci_memory_bar_decode(lo,hi,&addr))goto done;
 uint16_t disabled=(uint16_t)(command&~7u);
 config_write_command_locked(b,d,f,disabled);
 /* Verify the entire Command word, not just decode/DMA bits. Do not
  * touch BARs if the device did not accept the requested state. */
 if((uint16_t)config_read_locked(b,d,f,4)!=disabled){
  config_write_command_locked(b,d,f,command);
  if((uint16_t)config_read_locked(b,d,f,4)!=command)
   config_write_command_locked(b,d,f,disabled);
  goto done;
 }
 config_write_locked(b,d,f,0x10,~0u);
 if(wide)config_write_locked(b,d,f,0x14,~0u);
 uint32_t ml=config_read_locked(b,d,f,0x10);
 uint32_t mh=wide?config_read_locked(b,d,f,0x14):0;
 if(wide)config_write_locked(b,d,f,0x14,hi);
 config_write_locked(b,d,f,0x10,lo);
 /* Restore decoding only after verifying both saved BAR words. */
 if(config_read_locked(b,d,f,0x10)!=lo ||
    (wide&&config_read_locked(b,d,f,0x14)!=hi))goto done;
 config_write_command_locked(b,d,f,command);
 if((uint16_t)config_read_locked(b,d,f,4)!=command){
  /* Best-effort fail closed; a malfunctioning device may reject writes.
   * The caller must not bind this endpoint after any failed probe. */
  config_write_command_locked(b,d,f,disabled);
  goto done;
 }
 ok=pci_memory_bar_aperture(lo,hi,ml,mh,base,size);
done:
 config_release(flags);return ok;
}
uint32_t pci_read32(unsigned b,unsigned d,unsigned f,unsigned r){
 if(b>255||d>31||f>7||r>252||(r&3))return ~0u;
 unsigned long flags=config_acquire();
 out(0xcf8,0x80000000u|(b<<16)|(d<<11)|(f<<8)|r);
 uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"((uint16_t)0xcfc):"memory");
 config_release(flags);return v;
}
void pci_write32(unsigned b,unsigned d,unsigned f,unsigned r,uint32_t v){
 if(b>255||d>31||f>7||r>252||(r&3))return;
 unsigned long flags=config_acquire();
 out(0xcf8,0x80000000u|(b<<16)|(d<<11)|(f<<8)|r);out(0xcfc,v);
 config_release(flags);
}
#endif
static HardwareInfo info;
static unsigned char seen[256] __attribute__((unused));
static unsigned char buses[256];static unsigned count;
static void __attribute__((unused)) scan(void){info=(HardwareInfo){0};for(unsigned i=0;i<256;i++)seen[i]=0;count=1;buses[0]=0;seen[0]=1;for(unsigned k=0;k<count;k++){unsigned b=buses[k];for(unsigned d=0;d<32;d++){if((pci_read32(b,d,0,0)&0xffff)==0xffff)continue;unsigned nf=(pci_read32(b,d,0,0xc)&0x800000)?8:1;for(unsigned f=0;f<nf;f++){uint32_t id=pci_read32(b,d,f,0);if((id&0xffff)==0xffff)continue;uint32_t cl=pci_read32(b,d,f,8)>>16;info.pci_devices++;if((cl>>8)==1)info.storage++;if((cl>>8)==2)info.network++;if(cl==0x0604){unsigned sec=(pci_read32(b,d,f,0x18)>>8)&255;if(sec&&!seen[sec]&&count<256){seen[sec]=1;buses[count++]=sec;}}}}}}
int pci_find(uint16_t vendor,uint16_t device,unsigned *b,unsigned *d,unsigned *f){for(unsigned k=0;k<count;k++)for(unsigned j=0;j<32;j++)for(unsigned z=0;z<8;z++){if(pci_read32(buses[k],j,z,0)==((uint32_t)device<<16|vendor)){*b=buses[k];*d=j;*f=z;return 1;}}return 0;}
/* Read-only discovery: exact class/subclass/programming interface.
 * Never enable bus mastering or touch BARs during enumeration. */
int pci_find_class(uint32_t class_code,unsigned *b,unsigned *d,unsigned *f){
 if(class_code>0xffffffu||!b||!d||!f)return 0;
 for(unsigned k=0;k<count;k++)for(unsigned j=0;j<32;j++){
  unsigned bus=buses[k];
  if((pci_read32(bus,j,0,0)&0xffff)==0xffff)continue;
  unsigned nf=(pci_read32(bus,j,0,0xc)&0x800000)?8:1;
  for(unsigned z=0;z<nf;z++){
   if((pci_read32(bus,j,z,0)&0xffff)==0xffff)continue;
   if((pci_read32(bus,j,z,8)>>8)==class_code){*b=bus;*d=j;*f=z;return 1;}
  }
 }
 return 0;
}
int pci_wireless_candidate(uint16_t *vendor,uint16_t *device){
 for(unsigned k=0;k<count;k++)for(unsigned d=0;d<32;d++)for(unsigned f=0;f<8;f++){
  uint32_t id=pci_read32(buses[k],d,f,0);if((id&0xffff)==0xffff)continue;
  uint32_t cls=pci_read32(buses[k],d,f,8)>>16;if(cls!=0x0280)continue;
  if(vendor)*vendor=(uint16_t)id;
  if(device)*device=(uint16_t)(id>>16);
  return 1;
 }
 return 0;
}
HardwareInfo hardware_info(void){return info;}
#ifdef __aarch64__
extern uintptr_t arm_fdt_pointer;
void hardware_discover(void){uintptr_t a=arm_fdt_pointer;FdtInfo f;if(a>=0x40000000&&a<0x41000000-40&&fdt_scan((void*)a,0x41000000-a,&f)){info.fdt=1;info.fdt_nodes=f.nodes;}}
#else
static int rsdp_region(uintptr_t b,uintptr_t e,AcpiInfo *a){for(;b+20<=e;b+=16)if(acpi_rsdp((const void*)b,e-b,a))return 1;return 0;}
static uint64_t uefi_acpi_size(uint64_t a){const UefiBoot*h=uefi_boot;if(a>=UEFI_LIMIT)return 0;for(uint64_t i=0;i<h->map_bytes;i+=h->desc_bytes){const unsigned char*d=(void*)(h->map+i);unsigned type=*(const uint32_t*)d;uint64_t base=*(const uint64_t*)(d+8),pages=*(const uint64_t*)(d+24);if((type!=9&&type!=10&&type!=2&&type!=4)||a<base||pages>(UINT64_MAX-base)/4096)continue;uint64_t end=base+pages*4096;if(a<end)return end-a<UEFI_LIMIT-a?end-a:UEFI_LIMIT-a;}return 0;}
static void uefi_acpi(void){uint64_t a=uefi_boot->rsdp,n=uefi_acpi_size(a);AcpiInfo r;unsigned len;if(n<20||!acpi_rsdp((void*)a,n>4096?4096:n,&r))return;info.acpi=1;n=uefi_acpi_size(r.root);if(n<36||!acpi_sdt((void*)r.root,n>1048576?1048576:n,&len))return;const unsigned char*p=(void*)r.root;unsigned w=p[0]=='X'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?8:p[0]=='R'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?4:0;if(w&&(len-36)%w==0)info.acpi_tables=(len-36)/w;}
void hardware_discover(void){unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));if(cs&3)return;scan();if(uefi_boot){uefi_acpi();return;}AcpiInfo a;uint16_t segment;__asm__ volatile("movw 0x40e,%0":"=r"(segment));uintptr_t ebda=(uintptr_t)segment<<4;if(!((ebda>=0x80000&&ebda<=0x9fc00&&rsdp_region(ebda,ebda+1024,&a))||rsdp_region(0xe0000,0x100000,&a)))return;info.acpi=1;unsigned len;if(a.root<0x1000||a.root>=0x40000000-36||!acpi_sdt((void*)(uintptr_t)a.root,0x40000000-a.root<1048576?0x40000000-a.root:1048576,&len))return;const unsigned char*p=(void*)(uintptr_t)a.root;unsigned width=p[0]=='X'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?8:p[0]=='R'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?4:0;if(width&&(len-36)%width==0)info.acpi_tables=(len-36)/width;}
#endif
