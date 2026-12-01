#include "discovery.h"
#include "uefi_boot.h"
#ifdef __aarch64__
uint32_t pci_read32(unsigned b,unsigned d,unsigned f,unsigned r){(void)b;(void)d;(void)f;(void)r;return ~0u;}
void pci_write32(unsigned b,unsigned d,unsigned f,unsigned r,uint32_t v){(void)b;(void)d;(void)f;(void)r;(void)v;}
#else
static void out(uint16_t p,uint32_t v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p));}
uint32_t pci_read32(unsigned b,unsigned d,unsigned f,unsigned r){out(0xcf8,0x80000000u|(b<<16)|(d<<11)|(f<<8)|(r&0xfc));uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"((uint16_t)0xcfc));return v;}
void pci_write32(unsigned b,unsigned d,unsigned f,unsigned r,uint32_t v){out(0xcf8,0x80000000u|(b<<16)|(d<<11)|(f<<8)|(r&0xfc));out(0xcfc,v);}
#endif
static HardwareInfo info;
static AcpiMadt discovered_madt;
int hardware_acpi_madt(AcpiMadt*out){if(!out||!info.madt)return 0;*out=discovered_madt;return 1;}
static unsigned char seen[256] __attribute__((unused));
static unsigned char buses[256];static unsigned count;
static void __attribute__((unused)) scan(void){count=1;buses[0]=0;seen[0]=1;for(unsigned k=0;k<count;k++){unsigned b=buses[k];for(unsigned d=0;d<32;d++){if((pci_read32(b,d,0,0)&0xffff)==0xffff)continue;unsigned nf=(pci_read32(b,d,0,0xc)&0x800000)?8:1;for(unsigned f=0;f<nf;f++){uint32_t id=pci_read32(b,d,f,0);if((id&0xffff)==0xffff)continue;uint32_t classreg=pci_read32(b,d,f,8),cl=classreg>>16;info.pci_devices++;if((classreg>>8)==0x0c0330)info.usb_xhci_controllers++;if((cl>>8)==1)info.storage++;if((cl>>8)==2)info.network++;if(cl==0x0604){unsigned sec=(pci_read32(b,d,f,0x18)>>8)&255;if(sec&&!seen[sec]&&count<256){seen[sec]=1;buses[count++]=sec;}}}}}}
int pci_find(uint16_t vendor,uint16_t device,unsigned *b,unsigned *d,unsigned *f){for(unsigned k=0;k<count;k++)for(unsigned j=0;j<32;j++)for(unsigned z=0;z<8;z++){if(pci_read32(buses[k],j,z,0)==((uint32_t)device<<16|vendor)){*b=buses[k];*d=j;*f=z;return 1;}}return 0;}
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
static uint64_t uefi_acpi_size(uint64_t a){const UefiBoot*h=uefi_boot;if(!h||h->magic!=UEFI_MAGIC||h->desc_bytes<40||!h->map_bytes||h->map_bytes>262144||h->map_bytes%h->desc_bytes||h->map>=UEFI_LIMIT||h->map_bytes>UEFI_LIMIT-h->map||a>=UEFI_LIMIT)return 0;for(uint64_t i=0;i<h->map_bytes;i+=h->desc_bytes){const unsigned char*d=(void*)(h->map+i);unsigned type=*(const uint32_t*)d;uint64_t base=*(const uint64_t*)(d+8),pages=*(const uint64_t*)(d+24);if((type!=9&&type!=10&&type!=2&&type!=4)||a<base||pages>(UINT64_MAX-base)/4096)continue;uint64_t end=base+pages*4096;if(a<end)return end-a<UEFI_LIMIT-a?end-a:UEFI_LIMIT-a;}return 0;}
static void uefi_acpi(void){
 uint64_t a=uefi_boot->rsdp,n=uefi_acpi_size(a);AcpiInfo r;unsigned len;
 if(n<20||!acpi_rsdp((void*)a,n>4096?4096:n,&r))return;
 info.acpi=1;n=uefi_acpi_size(r.root);
 if(n<36||!acpi_sdt((void*)r.root,n>1048576?1048576:n,&len))return;
 const unsigned char*p=(void*)r.root;
 unsigned w=p[0]=='X'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?8:p[0]=='R'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?4:0;
 if(!w||(len-36)%w)return;
 info.acpi_tables=(len-36)/w;
 for(unsigned off=36;off<len;off+=w){
  uint64_t addr=0;for(unsigned j=0;j<w;j++)addr|=(uint64_t)p[off+j]<<(j*8);
  n=uefi_acpi_size(addr);if(n<44)continue;
  const unsigned char*t=(void*)addr;
  if(t[0]!='A'||t[1]!='P'||t[2]!='I'||t[3]!='C')continue;
  AcpiMadt m;if(!acpi_madt(t,n>1048576?1048576:n,&m))continue;
  discovered_madt=m;info.madt=1;info.acpi_enabled_cpus=m.enabled;info.acpi_online_capable_cpus=m.online_capable;
  info.acpi_disabled_cpus=m.disabled;info.acpi_x2apic_cpus=m.x2apic_enabled;
  info.acpi_madt_truncated=m.truncated;info.acpi_lapic_address=m.lapic_address;break;
 }
}
void hardware_discover(void){unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));if(cs&3)return;scan();if(uefi_boot){uefi_acpi();return;}AcpiInfo a;uint16_t segment;__asm__ volatile("movw 0x40e,%0":"=r"(segment));uintptr_t ebda=(uintptr_t)segment<<4;if(!((ebda>=0x80000&&ebda<=0x9fc00&&rsdp_region(ebda,ebda+1024,&a))||rsdp_region(0xe0000,0x100000,&a)))return;info.acpi=1;unsigned len;if(a.root<0x1000||a.root>=0x40000000-36||!acpi_sdt((void*)(uintptr_t)a.root,0x40000000-a.root<1048576?0x40000000-a.root:1048576,&len))return;const unsigned char*p=(void*)(uintptr_t)a.root;unsigned width=p[0]=='X'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?8:p[0]=='R'&&p[1]=='S'&&p[2]=='D'&&p[3]=='T'?4:0;if(width&&(len-36)%width==0)info.acpi_tables=(len-36)/width;}
#endif
