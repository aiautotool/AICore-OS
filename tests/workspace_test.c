#include "workspace.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char disk[WS_SECTORS][512],saved[WS_SECTORS][512];
static Workspace w;
static unsigned steps,fail;
static int read_sector(void*c,uint64_t l,unsigned char*b){(void)c;if(l>=WS_SECTORS)return 0;memcpy(b,disk[l],512);return 1;}
static int write_sector(void*c,uint64_t l,const unsigned char*b){(void)c;if(++steps==fail)return 0;assert(l&&l<WS_SECTORS);memcpy(disk[l],b,512);return 1;}
static int flush_sector(void*c){(void)c;return ++steps!=fail;}
static uint32_t crc(uint32_t c,const unsigned char*p,size_t n){while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return c;}
static void init(void){
 memset(disk,0,sizeof disk);memcpy(disk[0],"ACWORK1",8);memcpy(disk[1],"ACBANK1",8);disk[1][8]=1;
 uint32_t v=~crc(crc(~0u,disk[1]+8,8),disk[2],WS_BANK_SECTORS*512);
 for(unsigned i=0;i<4;i++)disk[1][16+i]=(unsigned char)(v>>(8*i));
}
int main(void){
 BlockDevice d={read_sector,0,WS_SECTORS,0,write_sector,flush_sector};init();
 assert(ws_mount(&w,d)&&ws_free(&w)==0);
 assert(ws_save(&w,0,"Plan.txt","first",5)&&w.generation==2);
 assert(ws_mount(&w,d)&&!strcmp(w.files[0].text,"first"));
 assert(ws_rename(&w,0,"Today.txt")&&ws_copy(&w,0,"Backup.txt"));
 assert(!ws_copy(&w,0,"today.TXT")&&!ws_rename(&w,0,"../outside"));
 assert(ws_move(&w,0,2)&&ws_mount(&w,d)&&w.files[0].state==2);
 assert(ws_move(&w,0,1)&&ws_move(&w,1,2)&&ws_move(&w,1,0));
 assert(ws_mount(&w,d)&&w.files[0].state==1&&!strcmp(w.files[0].name,"Today.txt")&&!w.files[1].state);
 /* UTF-8 body round trip and malformed input rejection. */
 const char vn[]="Tiếng Việt";
 assert(ws_save(&w,1,"Vietnamese.txt",vn,sizeof vn-1));
 assert(ws_mount(&w,d)&&!strcmp(w.files[1].text,vn));
 assert(!ws_save(&w,1,"Vietnamese.txt","\xc0\xaf",2));
 assert(!ws_save(&w,1,"Vietnamese.txt","\xed\xa0\x80",3));
 assert(!ws_save(&w,1,"Vietnamese.txt","\xe1\xbb",2));
 assert(!ws_save(&w,1,"Vietnamese.txt","\xc2\x85",2));
 assert(ws_copy(&w,1,"Vietnamese-copy.txt"));
 assert(ws_mount(&w,d)&&!strcmp(w.files[2].text,vn));
 assert(ws_move(&w,2,2)&&ws_move(&w,2,0));
 assert(ws_move(&w,1,2)&&ws_move(&w,1,0));
 memcpy(saved,disk,sizeof disk);
 /* Fault injection at each write and flush boundary: old or new complete version. */
 for(unsigned cut=1;cut<=WS_BANK_SECTORS+5;cut++){
  memcpy(disk,saved,sizeof disk);fail=0;steps=0;assert(ws_mount(&w,d));
  fail=cut;assert(!ws_save(&w,0,"Today.txt","second",6)&&!w.ready);fail=0;
  assert(ws_mount(&w,d));assert(!strcmp(w.files[0].text,"first")||!strcmp(w.files[0].text,"second"));
 }
 memcpy(disk,saved,sizeof disk);assert(ws_mount(&w,d));assert(ws_save(&w,0,"Today.txt","second",6));
 disk[1+w.bank*(1+WS_BANK_SECTORS)+1][100]^=1;
 assert(ws_mount(&w,d)&&!strcmp(w.files[0].text,"first"));
 disk[0][0]^=1;assert(!ws_mount(&w,d));
 puts("PASS persistent workspace CRUD, trash restore, fault injection and corrupted bank recovery");
}
