#include "physical.h"
#include "uefi_boot.h"
#include "discovery.h"
#ifdef __aarch64__
#include "arm64/platform.h"
#endif
#define HUGE (2ULL<<20)
#define MAX_EXTENTS 4096u
static uint64_t model_end,mapped_end,high_test;
static unsigned source,capacity;
uint64_t physical_model_end(void){return model_end;}
uint64_t physical_mapped_end(void){return mapped_end;}
uint64_t physical_high_test(void){return high_test;}
unsigned physical_source(void){return source;}
unsigned physical_capacity(void){return capacity;}
static uint32_t be(const unsigned char*p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static int same(const unsigned char*p,const char*s){while(*s&&*p==(unsigned char)*s){p++;s++;}return !*s&&!*p;}
static uint64_t cells(const unsigned char*p,unsigned n){return n==2?((uint64_t)be(p)<<32)|be(p+4):be(p);}
/* fdt_scan validates all offsets, lengths, names and tokens before this walk.
   Accept only QEMU virt's single root memory bank, no non-bootstrap reservations. */
int fdt_ram(const void*v,size_t n,uint64_t*base,uint64_t*size){FdtInfo info;if(!fdt_scan(v,n,&info))return 0;const unsigned char*p=v;unsigned off=be(p+8),str=be(p+12),end=off+be(p+36),depth=0,ac=2,sc=1,mem=0,found=0;uint64_t b=0,z=0;
 for(unsigned i=be(p+16);be(p+i)|be(p+i+4)|be(p+i+8)|be(p+i+12);i+=16){uint64_t a=cells(p+i,2),l=cells(p+i+8,2);if(a<0x40000000ULL||a>0x42000000ULL||l>0x42000000ULL-a)return 0;}
 for(unsigned i=off;i<end;){unsigned t=be(p+i);i+=4;if(t==1){const unsigned char*k=p+i;unsigned l=0;while(k[l])l++;depth++;if(depth==2){if(same(k,"reserved-memory"))return 0;mem=l>=7&&k[0]=='m'&&k[1]=='e'&&k[2]=='m'&&k[3]=='o'&&k[4]=='r'&&k[5]=='y'&&k[6]=='@';}i+=(l+4)&~3u;}else if(t==2){if(depth==2)mem=0;depth--;}else if(t==3){unsigned l=be(p+i),name=be(p+i+4);i+=8;const unsigned char*k=p+str+name;if(depth==1&&l==4){if(same(k,"#address-cells"))ac=be(p+i);if(same(k,"#size-cells"))sc=be(p+i);}if(depth==2&&mem&&same(k,"reg")){if(found++||ac<1||ac>2||sc<1||sc>2||l!=4*(ac+sc))return 0;b=cells(p+i,ac);z=cells(p+i+4*ac,sc);}i+=(l+3)&~3u;}else if(t==9)break;}
 if(found!=1||!z||b!=0x40000000ULL||z%RAM_GIB||z>64*RAM_GIB)return 0;
 *base=b;*size=z;return 1;}
static uint64_t contiguous(Pmm*p,uint64_t base){for(unsigned i=0;i<p->n;i++)if(p->r[i].base<=base&&p->r[i].end>base&&!p->r[i].used)return p->r[i].end;return 0;}
#ifndef __aarch64__
const UefiBoot *uefi_boot;
typedef struct __attribute__((packed)){uint64_t base,len;uint32_t type,attr;} E820;
static int uefi_memory(Pmm*p){const UefiBoot*h=uefi_boot;PmmRegion r[PMM_MAX_RANGES];unsigned n=0; if(h->magic!=UEFI_MAGIC||h->desc_bytes<40||!h->map_bytes||h->map_bytes>64*4096||h->map_bytes%h->desc_bytes)return 0;for(uint64_t i=0;i<h->map_bytes;i+=h->desc_bytes){const unsigned char*d=(void*)(h->map+i);uint32_t type=*(const uint32_t*)d;uint64_t a=*(const uint64_t*)(d+8),z=*(const uint64_t*)(d+24);if(type!=7||a>=RAM_LIMIT||!z||z>(RAM_LIMIT-a)/4096)continue;if(n==PMM_MAX_RANGES)return 0;r[n++]=(PmmRegion){a,z*4096,1};}if(!pmm_init(p,r,n,UEFI_KERNEL_END,RAM_LIMIT))return 0;source=4;for(unsigned i=0;i<p->n;i++)if(p->r[i].end>mapped_end)mapped_end=p->r[i].end;uint64_t meta=pmm_alloc(p,(MAX_EXTENTS*sizeof(PmmRange)+4095)/4096);if(!meta||!pmm_expand(p,(void*)meta,MAX_EXTENTS))return 0;capacity=p->capacity;return pmm_selftest(p);}
/* 0x500000..0x580000 is below model, outside AP stack region. Only touch
   after E820 verifies it is RAM. Initial PDPT and first 1 GiB stay intact. */
static int x86_map(Pmm*p){volatile uint64_t*pdpt=(void*)0x2000;uint64_t next=0x500000;for(unsigned i=0;i<p->n;i++){uint64_t b=p->r[i].base&~(HUGE-1),e=p->r[i].end;for(;b<e;b+=HUGE){if(b<RAM_GIB)continue;unsigned j=b>>30,k=(b>>21)&511;if(!pdpt[j]){if(next>=0x580000)return 0;volatile uint64_t*t=(void*)(uintptr_t)next;for(unsigned z=0;z<512;z++)t[z]=0;pdpt[j]=next|3;next+=4096;}volatile uint64_t*t=(void*)(uintptr_t)(pdpt[j]&0x000ffffffffff000ULL);if(!t[k])t[k]=b|0x83;}}uintptr_t cr3;__asm__ volatile("mov %%cr3,%0; mov %0,%%cr3":"=&r"(cr3)::"memory");return 1;}
#endif
int physical_init(Pmm*p,uint64_t model_base){uint64_t metadata;int hosted=0;
#ifdef __aarch64__
 extern uintptr_t arm_fdt_pointer;extern uint64_t arm_l1[];uint64_t b=0x40000000ULL,z=0;uintptr_t dt=arm_fdt_pointer;
 if(!arm_config_ok())return 0;
 if(dt<b||dt>=b+0x200000-40)dt=b;
 if(fdt_ram((void*)dt,b+0x200000-dt,&b,&z)){source=2;if(arm_config(3)&&z!=(uint64_t)arm_config(3)*RAM_GIB)return 0;}
 else{if(be((const unsigned char*)dt)==0xd00dfeed)return 0;unsigned gb=arm_config(3);if(!gb)gb=1;if(gb>64)return 0;z=(uint64_t)gb*RAM_GIB;source=3;}
 uint64_t pa;__asm__("mrs %0,id_aa64mmfr0_el1":"=r"(pa));const unsigned bits[]={32,36,40,42,44,48,52};unsigned idx=pa&15;if(idx>6||b+z>(1ULL<<bits[idx]))return 0;
 for(uint64_t a=b;a<b+z;a+=RAM_GIB)arm_l1[a>>30]=a|0x705;
 __asm__ volatile("dsb ishst; tlbi vmalle1is; dsb ish; isb":::"memory");
 PmmRegion r={b,z,1};if(!pmm_init(p,&r,1,b,b+z))return 0;metadata=0x41100000;
#else
 if(uefi_boot)return uefi_memory(p);
 unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));hosted=!!(cs&3);unsigned n=*(volatile uint16_t*)0x4ff0;const volatile E820*m=(const volatile E820*)0x5000;PmmRegion r[64];if(!n||n>64)return 0;for(unsigned i=0;i<n;i++)r[i]=(PmmRegion){m[i].base,m[i].len,m[i].type==1&&(m[i].attr&1)};
 uint64_t limit=RAM_LIMIT;if(!hosted){unsigned a,b,c,d;__asm__("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000000),"c"(0));if(a>=0x80000008){__asm__("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000008),"c"(0));unsigned bits=a&255;if(bits<32)return 0;if(bits<37)limit=1ULL<<bits;}else limit=HIGH_RAM;}
 if(!pmm_init(p,r,n,0x100000,hosted?RAM_GIB:limit))return 0;
 source=1;metadata=0x580000;
 if(!hosted){if(contiguous(p,0x500000)<metadata+MAX_EXTENTS*sizeof(PmmRange)||!x86_map(p))return 0;}
#endif
 model_end=contiguous(p,model_base);for(unsigned i=0;i<p->n;i++)if(p->r[i].end>mapped_end)mapped_end=p->r[i].end;
 if(!model_end||!pmm_reserve(p,0,model_base))return 0;
 if(!hosted&&!pmm_expand(p,(PmmRange*)(uintptr_t)metadata,MAX_EXTENTS))return 0;
 capacity=p->capacity;
 return pmm_selftest(p);}
/* Run only after pinning the model and disk payload. */
int physical_probe(Pmm*p){
 if(mapped_end>HIGH_RAM){uint64_t a=pmm_alloc_between(p,2,HIGH_RAM,RAM_LIMIT);if(!a)return 1;volatile uint64_t*w=(void*)(uintptr_t)a;w[0]=0x123456789abcdef0ULL;w[1023]=~0x123456789abcdef0ULL;if(w[0]!=0x123456789abcdef0ULL||w[1023]!=~0x123456789abcdef0ULL||!pmm_free(p,a,2))return 0;high_test=a;}
 return 1;}
