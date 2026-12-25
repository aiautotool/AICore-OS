#include "vfs.h"
#include "workspace.h"
#ifdef __aarch64__
int ata_open(BlockDevice*d){(void)d;return 0;}
int ata_workspace_open(BlockDevice*d){(void)d;return 0;}
#else
/* Legacy primary slave, LBA28 PIO, read-only, no DMA. No AHCI/NVMe. */
static inline void out(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline uint8_t in(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline uint16_t inw(uint16_t p){uint16_t v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static void settle(void){for(unsigned i=0;i<4;i++)(void)in(0x3f6);}
static int wait(int drq){for(unsigned i=0;i<200000;i++){unsigned s=in(0x1f7);if(!s||s==255)return 0;if(s&128)continue;if(s&0x21)return 0;if(!drq||(s&8))return 1;}return 0;}
static uint64_t capacity;static unsigned flush_supported;
/* READ SECTORS supports up to 256 sectors per command. REP INSW avoids
   a separate emulated port instruction for every word. */
static int read_many(void*ctx,uint64_t lba,unsigned char*b,unsigned n){
 (void)ctx;
 if(!n||n>128||lba>=capacity||n>capacity-lba||lba>=0x10000000ULL||n>0x10000000ULL-lba)return 0;
 out(0x1f6,0xf0|((lba>>24)&15));settle();if(!wait(0))return 0;
 out(0x1f2,n);out(0x1f3,lba);out(0x1f4,lba>>8);out(0x1f5,lba>>16);out(0x1f7,0x20);settle();
 while(n--){
  if(!wait(1))return 0;
  unsigned long words=256;
  __asm__ volatile("cld; rep insw":"+D"(b),"+c"(words):"d"((uint16_t)0x1f0):"memory","cc");
  settle();
 }
 return wait(0);
}
static int read(void*ctx,uint64_t lba,unsigned char*b){return read_many(ctx,lba,b,1);}
int ata_open(BlockDevice*d){unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));if(cs&3)return 0;out(0x3f6,2);out(0x1f6,0xb0);settle();if(in(0x1f7)==255)return 0;out(0x1f2,0);out(0x1f3,0);out(0x1f4,0);out(0x1f5,0);out(0x1f7,0xec);settle();if(!wait(1)||in(0x1f4)||in(0x1f5))return 0;uint16_t id[256];for(unsigned i=0;i<256;i++)id[i]=inw(0x1f0);if(!(id[49]&(1<<9)))return 0;flush_supported=(id[83]&(1u<<12))!=0;capacity=(uint32_t)id[60]|(uint32_t)id[61]<<16;if(capacity>0x10000000ULL)capacity=0x10000000ULL;if(!capacity)return 0;*d=(BlockDevice){read,0,capacity,read_many,0,0};return 1;}
static int write_workspace(void*ctx,uint64_t lba,const unsigned char*b){
 (void)ctx;if(!b||capacity!=WS_SECTORS||!lba||lba>=1+2*(1+WS_BANK_SECTORS))return 0;
 out(0x1f6,0xf0|((lba>>24)&15));settle();if(!wait(0))return 0;
 out(0x1f2,1);out(0x1f3,lba);out(0x1f4,lba>>8);out(0x1f5,lba>>16);out(0x1f7,0x30);settle();
 if(!wait(1))return 0;
 unsigned long words=256;__asm__ volatile("cld; rep outsw":"+S"(b),"+c"(words):"d"((uint16_t)0x1f0):"memory","cc");
 settle();return wait(0);
}
static int flush_workspace(void*ctx){
 (void)ctx;if(capacity!=WS_SECTORS||!flush_supported||!wait(0))return 0;
 out(0x1f7,0xe7);settle();return wait(0);
}
int ata_workspace_open(BlockDevice*d){
 unsigned a,b,c,e;__asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(e):"a"(1),"c"(0));
 if(!(c&(1u<<31)))return 0;
 __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(e):"a"(0x40000000),"c"(0));
 if(b!=0x54474354||c!=0x43544743||e!=0x47435447)return 0;
 BlockDevice dev;unsigned char marker[512];
 if(!d||!ata_open(&dev)||capacity!=WS_SECTORS||!flush_supported||!read(0,0,marker)||!ws_marker(marker))return 0;
 dev.write=write_workspace;dev.flush=flush_workspace;*d=dev;return 1;
}
#endif
