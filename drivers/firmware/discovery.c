#include "discovery.h"
static uint32_t le32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t be32(const unsigned char*p){return (uint32_t)p[3]|(uint32_t)p[2]<<8|(uint32_t)p[1]<<16|(uint32_t)p[0]<<24;}
static int same(const unsigned char*p,const char*s,unsigned n){for(unsigned i=0;i<n;i++)if(p[i]!=(unsigned char)s[i])return 0;return 1;}
static int sum0(const unsigned char*p,size_t n){unsigned char s=0;while(n--)s+=*p++;return !s;}
int acpi_rsdp(const void*v,size_t n,AcpiInfo*out){const unsigned char*p=v;if(!p||!out||n<20||!same(p,"RSD PTR ",8)||!sum0(p,20))return 0;unsigned rev=p[15];uint64_t root=le32(p+16);if(rev>=2){if(n<36)return 0;unsigned len=le32(p+20);if(len<36||len>n||!sum0(p,len))return 0;uint64_t x=le32(p+24)|((uint64_t)le32(p+28)<<32);if(x)root=x;}if(!root)return 0;*out=(AcpiInfo){rev,root};return 1;}
int acpi_sdt(const void*v,size_t n,unsigned*length){const unsigned char*p=v;if(!p||!length||n<36)return 0;unsigned len=le32(p+4);if(len<36||len>n||!sum0(p,len))return 0;*length=len;return 1;}
/* Parse only: CPU startup remains independent and never uses this data.
   Reject malformed lengths/checksums rather than trusting firmware entries. */
int acpi_madt(const void*v,size_t n,AcpiMadt*out){
 const unsigned char*p=v;unsigned len;if(!p||!out||n<44||!same(p,"APIC",4)||!acpi_sdt(p,n,&len)||len<44)return 0;
 AcpiMadt result={0};result.lapic_address=le32(p+36);unsigned override=0;
 for(unsigned off=44;off<len;){
  if(len-off<2)return 0;
  unsigned type=p[off],sz=p[off+1];if(sz<2||sz>len-off)return 0;
  if(type==0||type==9){
   if(sz<(type==0?8u:16u))return 0;
   uint32_t id=type==0?p[off+3]:le32(p+off+4),uid=type==0?p[off+2]:le32(p+off+12),flags=le32(p+off+(type==0?4:8));
   if(flags&1){
    for(unsigned i=0;i<result.stored;i++)if(result.cpu[i].apic_id==id)return 0;
    result.enabled++;if(type==9)result.x2apic_enabled++;
    if(result.stored<ACPI_MADT_MAX_CPUS)result.cpu[result.stored++]=(AcpiCpu){id,uid,flags,type==9};else result.truncated=1;
   }else if(flags&2)result.online_capable++;else result.disabled++;
  }else if(type==5){if(sz<12||override++)return 0;result.lapic_address=le32(p+off+4)|((uint64_t)le32(p+off+8)<<32);}
  off+=sz;
 }
 *out=result;return 1;
}
/* This deliberately admits only complete, legacy xAPIC topology. It builds a
   plan; it never touches an interrupt controller or starts a processor. */
unsigned acpi_madt_targets(const AcpiMadt*m,uint32_t bsp,uint8_t*targets,unsigned capacity){
 if(!m||!targets||m->truncated||m->enabled<2||m->enabled!=m->stored||m->stored>ACPI_MADT_MAX_CPUS||m->x2apic_enabled||m->lapic_address!=0xfee00000ULL||bsp>=255||capacity<m->enabled-1)return 0;
 unsigned n=0,found=0;
 for(unsigned i=0;i<m->stored;i++){
  uint32_t id=m->cpu[i].apic_id;if(!(m->cpu[i].flags&1)||m->cpu[i].x2apic||id>=255)return 0;
  for(unsigned j=0;j<i;j++)if(m->cpu[j].apic_id==id)return 0;
  if(id==bsp)found++;else targets[n++]=(uint8_t)id;
 }
 return found==1&&n==m->enabled-1?n:0;
}
static size_t zlen(const unsigned char*p,size_t n){size_t i=0;while(i<n&&p[i])i++;return i;}
int fdt_scan(const void*v,size_t n,FdtInfo*out){const unsigned char*p=v;if(!p||!out||n<40||be32(p)!=0xd00dfeed)return 0;uint32_t total=be32(p+4),off=be32(p+8),str=be32(p+12),ss=be32(p+32),sz=be32(p+36);if(total>n||total<40||off<40||(off&3)||off>total||sz>total-off||str<40||str>total||ss>total-str||be32(p+20)<17||be32(p+24)>17)return 0;if(off<str+ss&&str<off+sz)return 0;uint32_t rsv=be32(p+16),rsv_end=off<str?off:str;if(rsv<40||(rsv&7)||rsv>rsv_end)return 0;int term=0;while(rsv_end-rsv>=16){if(!(be32(p+rsv)|be32(p+rsv+4)|be32(p+rsv+8)|be32(p+rsv+12))){term=1;break;}rsv+=16;}if(!term)return 0;FdtInfo r={0};unsigned depth=0;size_t i=off,end=off+sz;while(end-i>=4){uint32_t t=be32(p+i);i+=4;if(t==1){size_t k=zlen(p+i,end-i);if(k==end-i||k>SIZE_MAX-4||((k+4)&~(size_t)3)>end-i||depth>=64||(!depth&&r.nodes))return 0;if(k>=7&&same(p+i,"memory@",7))r.memory_nodes++;if(k>=4&&same(p+i,"cpu@",4))r.cpu_nodes++;if(k>=4&&(same(p+i,"pci@",4)||same(p+i,"pcie",4)))r.pci_nodes++;r.nodes++;depth++;i+=(k+4)&~(size_t)3;}else if(t==2){if(!depth)return 0;depth--;}else if(t==3){if(!depth||end-i<8)return 0;size_t l=be32(p+i),name=be32(p+i+4);i+=8;if(name>=ss||zlen(p+str+name,ss-name)==ss-name||l>end-i||l>SIZE_MAX-3||((l+3)&~(size_t)3)>end-i)return 0;i+=(l+3)&~(size_t)3;}else if(t==4){}else if(t==9){if(depth||!r.nodes)return 0;*out=r;return 1;}else return 0;}return 0;}
