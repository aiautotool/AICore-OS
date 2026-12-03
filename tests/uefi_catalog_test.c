#include "uefi_catalog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void put64(unsigned char *p,uint64_t v){for(unsigned i=0;i<8;i++)p[i]=(unsigned char)(v>>(8*i));}
int main(void){
 unsigned char b[128]={0};UefiCatalogEntry e={0};UefiBoot h={0};
 put64(b,104);put64(b+8,123456);const char *s="KERNEL.ELF";for(unsigned i=0;s[i];i++)b[80+2*i]=(unsigned char)s[i];
 assert(catalog_decode(b,104,&e)==1&&!strcmp(e.name,s)&&e.bytes==123456&&!e.directory);
 assert(catalog_matches(&e,"kernel")&&catalog_matches(&e,".elf")&&!catalog_matches(&e,"model"));
 assert(!catalog_decode(b,81,&e));put64(b,200);assert(!catalog_decode(b,104,&e));put64(b,104);
 b[80]='/';assert(!catalog_decode(b,104,&e));b[80]='K';
 b[80]=0xe1;b[81]=0x1e; /* U+1EE1 */
 assert(catalog_decode(b,104,&e)==1&&!memcmp(e.name,"ỡ",3));
 h.catalog_version=UEFI_CATALOG_VERSION;h.catalog_state=UEFI_CATALOG_PARTIAL;h.catalog_count=1;h.catalog[0]=e;
 assert(catalog_count(&h)==1);h.catalog_count=UEFI_CATALOG_CAP+1;assert(!catalog_count(&h));
 puts("PASS bounded UEFI root catalog decoding, metadata and filename search");
}
