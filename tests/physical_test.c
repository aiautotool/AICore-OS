#include "physical.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static unsigned char d[256];static unsigned i;
static void be32(unsigned off,uint32_t n){d[off]=n>>24;d[off+1]=n>>16;d[off+2]=n>>8;d[off+3]=n;}
static void push(uint32_t n){be32(i,n);i+=4;}
static void node(const char*s){push(1);size_t n=strlen(s)+1;memcpy(d+i,s,n);i+=(n+3)&~3u;}
static void prop(unsigned name,uint32_t value){push(3);push(4);push(name);push(value);}
static unsigned make(uint64_t size,int reserved){memset(d,0,sizeof d);i=56;node("");prop(0,2);prop(15,2);node("memory@40000000");push(3);push(16);push(27);push(0);push(0x40000000);push(size>>32);push(size);push(2);if(reserved){node("reserved-memory");push(2);}push(2);push(9);unsigned str=i;const char strings[]="#address-cells\0#size-cells\0reg";memcpy(d+i,strings,sizeof strings);i+=sizeof strings;be32(0,0xd00dfeed);be32(4,i);be32(8,56);be32(12,str);be32(16,40);be32(20,17);be32(24,16);be32(32,sizeof strings);be32(36,str-56);return i;}
int main(void){uint64_t b,z;for(unsigned g=1;g<=64;g*=2){unsigned n=make((uint64_t)g<<30,0);assert(fdt_ram(d,n,&b,&z)&&b==1ULL<<30&&z==(uint64_t)g<<30);assert(!fdt_ram(d,n-1,&b,&z));}unsigned n=make(65ULL<<30,0);assert(!fdt_ram(d,n,&b,&z));n=make(4ULL<<30,1);assert(!fdt_ram(d,n,&b,&z));n=make(4ULL<<30,0);be32(44,0x50000000);be32(52,4096);assert(!fdt_ram(d,n,&b,&z));puts("PASS FDT 1/2/4/8/16/32/64 GiB, malformed bounds and unsupported reservations");}
