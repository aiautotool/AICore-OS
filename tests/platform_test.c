#include "discovery.h"
#include "vfs.h"
#include "ethernet.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void be32(unsigned char*p,uint32_t v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static void be16(unsigned char*p,unsigned v){p[0]=v>>8;p[1]=v;}
static void fixsum(unsigned char*p,unsigned n,unsigned off){p[off]=0;unsigned char s=0;for(unsigned i=0;i<n;i++)s+=p[i];p[off]=(unsigned char)(0-s);}
static unsigned char disk[2048];
static int readblock(void*ctx,uint64_t lba,unsigned char*out){(void)ctx;if(lba>=4)return 0;memcpy(out,disk+lba*512,512);return 1;}
int main(void){
    unsigned char rsdp[36]={0};memcpy(rsdp,"RSD PTR ",8);rsdp[15]=2;rsdp[16]=0x10;rsdp[20]=36;rsdp[24]=0x20;fixsum(rsdp,20,8);fixsum(rsdp,36,32);AcpiInfo a;assert(acpi_rsdp(rsdp,sizeof rsdp,&a)&&a.root==0x20&&a.revision==2);assert(!acpi_rsdp(rsdp,35,&a));rsdp[35]^=1;assert(!acpi_rsdp(rsdp,sizeof rsdp,&a));
    unsigned char sdt[40]={0};memcpy(sdt,"RSDT",4);sdt[4]=40;fixsum(sdt,40,9);unsigned len;assert(acpi_sdt(sdt,40,&len)&&len==40);assert(!acpi_sdt(sdt,39,&len));sdt[39]^=1;assert(!acpi_sdt(sdt,40,&len));
    /* Mixed LAPIC/x2APIC records, offline-capable CPU and LAPIC override. */
    unsigned char madt[96]={0};memcpy(madt,"APIC",4);madt[4]=96;
    madt[36]=0x00;madt[37]=0x00;madt[38]=0xe0;madt[39]=0xfe;
    madt[44]=0;madt[45]=8;madt[46]=1;madt[47]=3;madt[48]=1;
    madt[52]=9;madt[53]=16;madt[56]=7;madt[60]=1;madt[64]=2;
    madt[68]=0;madt[69]=8;madt[70]=3;madt[71]=8;madt[72]=2;
    madt[76]=5;madt[77]=12;madt[80]=0x00;madt[81]=0x10;madt[84]=1;
    madt[88]=42;madt[89]=8;fixsum(madt,sizeof madt,9);
    AcpiMadt m;assert(acpi_madt(madt,sizeof madt,&m));
    assert(m.enabled==2&&m.stored==2&&m.online_capable==1&&m.x2apic_enabled==1);
    assert(m.cpu[0].apic_id==3&&m.cpu[1].apic_id==7&&m.lapic_address==0x100001000ULL);
    /* A startup plan fails closed for unrepresentable or incomplete topology. */
    uint8_t ids[ACPI_MADT_MAX_CPUS];
    assert(!acpi_madt_targets(&m,3,ids,sizeof ids)); /* x2APIC and override */
    m.x2apic_enabled=0;m.cpu[1].x2apic=0;m.lapic_address=0xfee00000;
    assert(acpi_madt_targets(&m,3,ids,sizeof ids)==1&&ids[0]==7);
    assert(!acpi_madt_targets(&m,9,ids,sizeof ids)); /* BSP absent */
    assert(!acpi_madt_targets(&m,3,ids,0));
    m.truncated=1;assert(!acpi_madt_targets(&m,3,ids,sizeof ids));m.truncated=0;
    m.cpu[1].apic_id=3;assert(!acpi_madt_targets(&m,3,ids,sizeof ids));
    m.cpu[1].apic_id=255;assert(!acpi_madt_targets(&m,3,ids,sizeof ids));
    assert(!acpi_madt(madt,sizeof madt-1,&m));
    madt[45]=0;fixsum(madt,sizeof madt,9);assert(!acpi_madt(madt,sizeof madt,&m));
    madt[45]=8;madt[56]=3;fixsum(madt,sizeof madt,9);assert(!acpi_madt(madt,sizeof madt,&m));
    madt[56]=7;fixsum(madt,sizeof madt,9);madt[95]^=1;assert(!acpi_madt(madt,sizeof madt,&m));
    unsigned char fdt[128]={0};be32(fdt,0xd00dfeed);be32(fdt+4,128);be32(fdt+8,56);be32(fdt+12,120);be32(fdt+16,40);be32(fdt+20,17);be32(fdt+24,16);be32(fdt+32,8);unsigned i=56;be32(fdt+i,1);i+=8;be32(fdt+i,1);i+=4;memcpy(fdt+i,"memory@0",9);i+=12;be32(fdt+i,2);i+=4;be32(fdt+i,1);i+=4;memcpy(fdt+i,"cpu@0",6);i+=8;be32(fdt+i,2);i+=4;be32(fdt+i,2);i+=4;be32(fdt+i,9);i+=4;be32(fdt+36,i-56);FdtInfo fi;assert(fdt_scan(fdt,128,&fi)&&fi.nodes==3&&fi.cpu_nodes==1&&fi.memory_nodes==1);assert(!fdt_scan(fdt,127,&fi));be32(fdt+i-4,2);assert(!fdt_scan(fdt,128,&fi));
    puts("PASS ACPI checksums/lengths, FDT bounds and nesting");
    memcpy(disk,"AICFS1\0\0",8);disk[8]=0x11;disk[9]=0x04;for(unsigned j=512;j<2048;j++)disk[j]=(unsigned char)(j*17);AicFs fs;assert(vfs_mount(&fs,(BlockDevice){readblock,0,4,0,0,0})&&fs.bytes==1041);unsigned char out[1000];assert(vfs_read(&fs,13,out,1000)&&!memcmp(out,disk+525,1000));assert(!vfs_read(&fs,1000,out,42));assert(vfs_read(&fs,1041,out,0));assert(!vfs_read(&fs,UINT64_MAX,out,1));disk[9]=0xff;assert(!vfs_mount(&fs,(BlockDevice){readblock,0,4,0,0,0}));puts("PASS AICFS mount, cross-sector read, EOF and malformed size");
    const unsigned char mac[]={0x52,0x54,0,1,2,3},ip[]={10,0,2,15},peer[]={2,0,0,0,0,1},src[]={10,0,2,2};unsigned char f[64]={0};memset(f,255,6);memcpy(f+6,peer,6);be16(f+12,0x806);be16(f+14,1);be16(f+16,0x800);f[18]=6;f[19]=4;be16(f+20,1);memcpy(f+22,peer,6);memcpy(f+28,src,4);memcpy(f+38,ip,4);assert(!net_reply(f,41,mac,ip));assert(net_reply(f,42,mac,ip)==42&&f[21]==2&&!memcmp(f,peer,6)&&!memcmp(f+22,mac,6)&&!memcmp(f+38,src,4));
    memset(f,0,sizeof f);memcpy(f,mac,6);memcpy(f+6,peer,6);be16(f+12,0x800);unsigned char*p=f+14;p[0]=0x45;be16(p+2,29);p[8]=64;p[9]=1;memcpy(p+12,src,4);memcpy(p+16,ip,4);be16(p+10,net_checksum(p,20));p[20]=8;p[28]=0xab;be16(p+22,net_checksum(p+20,9));unsigned char good[64];memcpy(good,f,64);p[28]^=1;assert(!net_reply(f,43,mac,ip));memcpy(f,good,64);assert(net_reply(f,43,mac,ip)==43&&p[20]==0&&!net_checksum(p,20)&&!net_checksum(p+20,9)&&!memcmp(p+16,src,4));puts("PASS ARP, IPv4/ICMP echo, odd-byte checksum, invalid frames");return 0;}
