#include "rtl8139.h"
#include "discovery.h"
#include "ethernet.h"
#include "tcp.h"
#include "config.h"
#include "rest.h"
static unsigned ready,rx,tx;

unsigned nic_ready(void){return ready;}unsigned nic_rx(void){return rx;}unsigned nic_tx(void){return tx;}
#ifdef __aarch64__
#include "arm64/platform.h"
/* Modern virtio-mmio, fixed QEMU virt board window; split rings, no offloads. */
#define NQ 8u
#define BUF 2048u
typedef struct {uint64_t addr;uint32_t len;uint16_t flags,next;} Desc;
typedef struct {uint16_t flags,idx,ring[NQ],event;} Avail;
typedef struct {uint32_t id,len;} UsedElem;
typedef struct {uint16_t flags,idx;UsedElem ring[NQ];uint16_t event;} Used;
typedef struct {Desc d[NQ];Avail a;Used u;} Queue;
static volatile uint32_t *mmio;static volatile Queue *rq,*tq;static uintptr_t rb,tb;static uint16_t seen,ts;static unsigned char mac[6];
static void barrier(void){__asm__ volatile("dmb osh":::"memory");}
static uint32_t reg(unsigned n){return mmio[n/4];}
static void wr(unsigned n,uint32_t v){mmio[n/4]=v;}
static void addr(unsigned n,uintptr_t p){wr(n,(uint32_t)p);wr(n+4,p>>32);}
static int queue(unsigned sel,volatile Queue*q){wr(0x30,sel);if(reg(0x34)<NQ||reg(0x44))return 0;wr(0x38,NQ);addr(0x80,(uintptr_t)&q->d);addr(0x90,(uintptr_t)&q->a);addr(0xa0,(uintptr_t)&q->u);wr(0x44,1);return 1;}
static int send(const unsigned char*f,unsigned n){if(!ready||n>1514)return 0;barrier();for(unsigned j=0;j<100000&&tq->u.idx!=ts;j++){arm_yield();barrier();}if(tq->u.idx!=ts)return 0;volatile unsigned char*b=(void*)tb;/* VERSION_1 uses 12-byte virtio_net_hdr. */for(unsigned i=0;i<12;i++)b[i]=0;for(unsigned i=0;i<n;i++)b[12+i]=f[i];for(unsigned i=n;i<60;i++)b[12+i]=0;tq->d[0]=(Desc){tb,12+(n<60?60:n),0,0};tq->a.ring[ts%NQ]=0;barrier();tq->a.idx=++ts;barrier();wr(0x50,1);tx++;return 1;}
int nic_init(Pmm*p){for(unsigned i=0;i<32;i++){mmio=(volatile uint32_t*)(0x0a000000UL+0x200*i);if(reg(0)==0x74726976&&reg(4)==2&&reg(8)==1)goto found;}return 0;
found:wr(0x70,0);for(unsigned i=0;i<100000&&reg(0x70);i++)arm_yield();if(reg(0x70))return 0;wr(0x70,3);wr(0x14,0);uint32_t lo=reg(0x10);wr(0x14,1);if(!(reg(0x10)&1)||!(lo&(1u<<5)))goto fail;wr(0x24,0);wr(0x20,1u<<5);wr(0x24,1);wr(0x20,1);wr(0x70,11);if(!(reg(0x70)&8))goto fail;
 uintptr_t mem=pmm_alloc(p,7);if(!mem)goto fail;for(unsigned i=0;i<7*4096;i++)((volatile unsigned char*)mem)[i]=0;rq=(void*)mem;tq=(void*)(mem+4096);rb=mem+8192;tb=mem+24576;
 if(!queue(0,rq)||!queue(1,tq))goto fail;for(unsigned i=0;i<6;i++)mac[i]=((volatile unsigned char*)mmio)[0x100+i];for(unsigned i=0;i<NQ;i++){rq->d[i]=(Desc){rb+i*BUF,BUF,2,0};rq->a.ring[i]=i;}barrier();rq->a.idx=NQ;barrier();wr(0x70,15);ready=1;wr(0x50,0);net_config_init(mac,send,nic_poll,arm_ticks,arm_frequency());net_dhcp();tcp_init(mac,net_ip,send,nic_poll,arm_ticks,arm_frequency());return 1;
fail:wr(0x70,128);return 0;}
void nic_poll(void){if(!ready)return;barrier();for(unsigned k=0;k<NQ&&seen!=rq->u.idx;k++){barrier();UsedElem u=rq->u.ring[seen%NQ];if(u.id>=NQ||u.len>BUF||u.len<12){ready=0;wr(0x70,128);return;}unsigned char f[1518];unsigned n=u.len-12;volatile unsigned char*b=(void*)(rb+u.id*BUF+12);if(n<=sizeof f){for(unsigned j=0;j<n;j++)f[j]=b[j];rx++;unsigned r=net_reply(f,n,mac,net_ip);if(r)send(f,r);else{net_control_input(f,n);tcp_input(f,n);}}seen++;unsigned a=rq->a.idx;rq->a.ring[a%NQ]=u.id;barrier();rq->a.idx=a+1;barrier();wr(0x50,0);}uint32_t irq=reg(0x60);if(irq)wr(0x64,irq);}

#else
static uint16_t port;static uintptr_t dma;static unsigned pos,slot;static unsigned char mac[6];
static int send(const unsigned char*,unsigned);
static void o8(unsigned r,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"((uint16_t)(port+r)));}
static void o16(unsigned r,uint16_t v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"((uint16_t)(port+r)));}
static void o32(unsigned r,uint32_t v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"((uint16_t)(port+r)));}
static uint8_t i8(unsigned r){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"((uint16_t)(port+r)));return v;}
static uint32_t i32(unsigned r){uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"((uint16_t)(port+r)));return v;}
int nic_init(Pmm*p){unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));if(cs&3)return 0;unsigned b,d,f;if(!pci_find(0x10ec,0x8139,&b,&d,&f))return 0;uint32_t bar=pci_read32(b,d,f,0x10);if(!(bar&1)||!(bar&~3u)||(bar&~3u)>0xff00)return 0;port=bar&~3u;uint32_t cmd=pci_read32(b,d,f,4);pci_write32(b,d,f,4,(cmd&0xffff)|5);o8(0x52,0);o8(0x37,0x10);for(unsigned i=0;i<100000&&(i8(0x37)&0x10);i++)__asm__ volatile("pause");if(i8(0x37)&0x10)return 0;
    dma=pmm_alloc_between(p,5,0,1ULL<<32);if(!dma)return 0;for(unsigned i=0;i<5*4096;i++)((volatile unsigned char*)dma)[i]=0;for(unsigned i=0;i<6;i++)mac[i]=i8(i);o16(0x3c,0);o16(0x3e,0xffff);o32(0x30,dma);o16(0x38,0xfff0);for(unsigned i=0;i<4;i++)o32(0x20+4*i,dma+12288+i*2048);o8(0x37,0x0c);o32(0x44,0x0000e78a);/* 8 KiB ring, wrap, physical+broadcast */o32(0x40,0x03000700);ready=1;net_config_init(mac,send,nic_poll,rest_ticks,1000000000ULL);net_dhcp();tcp_init(mac,net_ip,send,nic_poll,rest_ticks,1000000000ULL);return 1;}
static int send(const unsigned char*f,unsigned n){unsigned r=0x10+4*slot;if(n>1514||!(i32(r)&(1u<<13)))return 0;volatile unsigned char*d=(void*)(dma+12288+slot*2048);for(unsigned i=0;i<n;i++)d[i]=f[i];for(unsigned i=n;i<60;i++)d[i]=0;__atomic_thread_fence(__ATOMIC_SEQ_CST);o32(r,n<60?60:n);slot=(slot+1)&3;tx++;return 1;}
void nic_poll(void){if(!ready)return;for(unsigned z=0;z<8&&!(i8(0x37)&1);z++){volatile unsigned char*b=(void*)(dma+pos);__atomic_thread_fence(__ATOMIC_ACQUIRE);unsigned status=b[0]|b[1]<<8,len=b[2]|b[3]<<8;if(len==0xfff0)return;if(!(status&1)||len<18||len>1522){/* fail closed on corrupt RX, no reuse of live DMA */o8(0x37,0);ready=0;return;}unsigned char frame[1518];for(unsigned i=0;i<len-4;i++)frame[i]=b[i+4];rx++;unsigned n=net_reply(frame,len-4,mac,net_ip);if(n)send(frame,n);else{net_control_input(frame,len-4);tcp_input(frame,len-4);}pos=(pos+len+4+3)&~3u;pos&=8191;o16(0x38,(uint16_t)(pos-16));o16(0x3e,0xffff);}}
#endif
