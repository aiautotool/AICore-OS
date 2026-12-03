#ifndef AICORE_UEFI_CATALOG_H
#define AICORE_UEFI_CATALOG_H
#include "uefi_boot.h"
#include <stddef.h>
static inline uint64_t catalog_le64(const unsigned char *p){
 uint64_t v=0;for(unsigned i=0;i<8;i++)v|=(uint64_t)p[i]<<(8*i);return v;
}
/* EFI_FILE_INFO has Size at 0, FileSize at 8, Attribute at 72 and
 * a terminated UTF-16 filename at 80. Never interpret names as paths. */
static inline int catalog_decode(const unsigned char *p,size_t n,UefiCatalogEntry *out){
 if(!p||!out||n<82)return 0;
 uint64_t size=catalog_le64(p);if(size<82||size>n||(size&1))return 0;
 UefiCatalogEntry entry;volatile unsigned char *clear=(volatile unsigned char *)&entry;
 for(size_t i=0;i<sizeof entry;i++)clear[i]=0;
 entry.bytes=catalog_le64(p+8);
 entry.directory=(catalog_le64(p+72)&16)!=0;
 unsigned used=0,terminated=0;
 for(size_t i=80;i+1<size;i+=2){
  unsigned c=p[i]|(unsigned)p[i+1]<<8;
  if(!c){terminated=1;break;}
  if(c<32||(c>=127&&c<=159)||c=='/'||c=='\\'||c==':'||
     (c>=0xd800&&c<=0xdfff)||c==0x2028||c==0x2029||
     (c>=0x202a&&c<=0x202e)||(c>=0x2066&&c<=0x2069))return 0;
  unsigned bytes=c<128?1:c<2048?2:3;if(used+bytes>=UEFI_NAME_CAP)return 0;
  if(bytes==1)entry.name[used++]=(char)c;
  else if(bytes==2){entry.name[used++]=(char)(0xc0|(c>>6));entry.name[used++]=(char)(0x80|(c&63));}
  else{entry.name[used++]=(char)(0xe0|(c>>12));entry.name[used++]=(char)(0x80|((c>>6)&63));entry.name[used++]=(char)(0x80|(c&63));}
 }
 if(!terminated||!used)return 0;
 if(entry.name[0]=='.'&&(!entry.name[1]||(entry.name[1]=='.'&&!entry.name[2])))return 2;
 volatile unsigned char *dst=(volatile unsigned char *)out;
 const unsigned char *src=(const unsigned char *)&entry;
 for(size_t i=0;i<sizeof entry;i++)dst[i]=src[i];
 return 1;
}
static inline unsigned catalog_count(const UefiBoot *h){
 return h&&h->catalog_version==UEFI_CATALOG_VERSION&&h->catalog_count<=UEFI_CATALOG_CAP&&
 (h->catalog_state==UEFI_CATALOG_COMPLETE||h->catalog_state==UEFI_CATALOG_PARTIAL)?h->catalog_count:0;
}
static inline unsigned catalog_lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static inline int catalog_matches(const UefiCatalogEntry *e,const char *q){
 if(!e||!q)return 0;
 if(!*q)return 1;
 for(unsigned i=0;i<UEFI_NAME_CAP&&e->name[i];i++){
  unsigned j=0;while(i+j<UEFI_NAME_CAP&&e->name[i+j]&&q[j]&&catalog_lower((unsigned char)e->name[i+j])==catalog_lower((unsigned char)q[j]))j++;
  if(!q[j])return 1;
 }
 return 0;
}
#endif
