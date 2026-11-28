#include "vfs.h"
#ifdef __aarch64__
#include "arm64/platform.h"
/* Modern virtio-mmio, single polled queue; DMA buffers are pinned kernel BSS. */
typedef struct {uint64_t addr;uint32_t len;uint16_t flags,next;} Desc;
static volatile Desc desc[8] __attribute__((aligned(16)));
static volatile struct {uint16_t flags,idx,ring[8];} avail __attribute__((aligned(2)));
static volatile struct {uint16_t flags,idx;struct {uint32_t id,len;} ring[8];} used __attribute__((aligned(4)));
static volatile struct {uint32_t type,reserved;uint64_t sector;} hdr;
static volatile unsigned char data[65536] __attribute__((aligned(4096))),status;
static volatile uint32_t *mmio;
static uint64_t cap;static uint16_t seq;static unsigned ready,ro,flush_supported;
static void mb(void){__asm__ volatile("dmb osh":::"memory");}
static unsigned r(unsigned n){return mmio[n/4];}
static void w(unsigned n,uint32_t v){mmio[n/4]=v;}
static void addr(unsigned n,uintptr_t a){w(n,a);w(n+4,a>>32);}
static int io(unsigned type,uint64_t lba,unsigned char*out,const unsigned char*in,unsigned count){
 if(!ready||count>128||(!count&&type!=4)||lba>cap||count>cap-lba||(type==1&&ro))return 0;
 unsigned bytes=count*512;hdr.type=type;hdr.reserved=0;hdr.sector=lba;status=255;
 if(in)for(unsigned i=0;i<bytes;i++)data[i]=in[i];
 desc[0]=(Desc){(uintptr_t)&hdr,16,1,type==4?2:1};desc[1]=(Desc){(uintptr_t)data,bytes,1|(type==0?2:0),2};desc[2]=(Desc){(uintptr_t)&status,1,2,0};
 avail.ring[seq%8]=0;mb();avail.idx=++seq;mb();w(0x50,0);
 uint64_t start=arm_ticks(),limit=arm_frequency()*5;
 while(used.idx!=seq){if(arm_ticks()-start>limit){ready=0;w(0x70,128);return 0;}arm_yield();mb();}
 mb();unsigned id=used.ring[(uint16_t)(seq-1)%8].id,len=used.ring[(uint16_t)(seq-1)%8].len;
 unsigned irq=r(0x60);if(irq)w(0x64,irq);
 if(id||len!=(type==0?bytes+1:1)||status)return 0;
 if(out)for(unsigned i=0;i<bytes;i++)out[i]=data[i];
 return 1;
}
static int read_many(void*c,uint64_t l,unsigned char*b,unsigned n){(void)c;return io(0,l,b,0,n);}
static int read_one(void*c,uint64_t l,unsigned char*b){return read_many(c,l,b,1);}
static int write_one(void*c,uint64_t l,const unsigned char*b){(void)c;return io(1,l,0,b,1);}
static int flush(void*c){(void)c;return flush_supported&&io(4,0,0,0,0);}
int virtio_blk_open(BlockDevice*d){
 if(ready)goto opened;
 for(unsigned i=0;i<32;i++){mmio=(void*)(0x0a000000UL+i*0x200);if(r(0)==0x74726976&&r(4)==2&&r(8)==2)goto found;}return 0;
found:w(0x70,0);for(unsigned i=0;i<100000&&r(0x70);i++)arm_yield();if(r(0x70))return 0;w(0x70,3);w(0x14,0);unsigned lo=r(0x10);w(0x14,1);if(!(r(0x10)&1))goto fail;ro=!!(lo&(1u<<5));flush_supported=!!(lo&(1u<<9));w(0x24,0);w(0x20,lo&((1u<<5)|(1u<<9)));w(0x24,1);w(0x20,1);w(0x70,11);if(!(r(0x70)&8))goto fail;
 w(0x30,0);if(r(0x34)<8||r(0x44))goto fail;w(0x38,8);addr(0x80,(uintptr_t)desc);addr(0x90,(uintptr_t)&avail);addr(0xa0,(uintptr_t)&used);w(0x44,1);cap=(uint64_t)r(0x104)<<32|r(0x100);if(!cap)goto fail;mb();w(0x70,15);ready=1;
opened:*d=(BlockDevice){read_one,0,cap,read_many,ro||!flush_supported?0:write_one,ro||!flush_supported?0:flush};return 1;
fail:w(0x70,128);return 0;}
#else
int virtio_blk_open(BlockDevice*d){(void)d;return 0;}
#endif
