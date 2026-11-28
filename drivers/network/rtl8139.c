#include "rtl8139.h"
#include "discovery.h"
#include "ethernet.h"
static unsigned ready,rx,tx;
unsigned nic_ready(void){return ready;}unsigned nic_rx(void){return rx;}unsigned nic_tx(void){return tx;}
#ifdef __aarch64__
int nic_init(Pmm*p){(void)p;return 0;}void nic_poll(void){}
#else
static uint16_t port;static uintptr_t dma;static unsigned pos,slot;static unsigned char mac[6];static const unsigned char ip[4]={10,0,2,15};
static void o8(unsigned r,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"((uint16_t)(port+r)));}
static void o16(unsigned r,uint16_t v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"((uint16_t)(port+r)));}
static void o32(unsigned r,uint32_t v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"((uint16_t)(port+r)));}
static uint8_t i8(unsigned r){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"((uint16_t)(port+r)));return v;}
static uint32_t i32(unsigned r){uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"((uint16_t)(port+r)));return v;}
int nic_init(Pmm*p){unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));if(cs&3)return 0;unsigned b,d,f;if(!pci_find(0x10ec,0x8139,&b,&d,&f))return 0;uint32_t bar=pci_read32(b,d,f,0x10);if(!(bar&1)||!(bar&~3u)||(bar&~3u)>0xff00)return 0;port=bar&~3u;uint32_t cmd=pci_read32(b,d,f,4);pci_write32(b,d,f,4,(cmd&0xffff)|5);o8(0x52,0);o8(0x37,0x10);for(unsigned i=0;i<100000&&(i8(0x37)&0x10);i++)__asm__ volatile("pause");if(i8(0x37)&0x10)return 0;
    dma=pmm_alloc(p,5);if(!dma)return 0;for(unsigned i=0;i<5*4096;i++)((volatile unsigned char*)dma)[i]=0;for(unsigned i=0;i<6;i++)mac[i]=i8(i);o16(0x3c,0);o16(0x3e,0xffff);o32(0x30,dma);o16(0x38,0xfff0);for(unsigned i=0;i<4;i++)o32(0x20+4*i,dma+12288+i*2048);o8(0x37,0x0c);o32(0x44,0x0000e78a);/* 8 KiB ring, wrap, physical+broadcast */o32(0x40,0x03000700);ready=1;return 1;}
static void send(unsigned char*f,unsigned n){unsigned r=0x10+4*slot;if(!(i32(r)&(1u<<13)))return;volatile unsigned char*d=(void*)(dma+12288+slot*2048);for(unsigned i=0;i<n;i++)d[i]=f[i];for(unsigned i=n;i<60;i++)d[i]=0;__atomic_thread_fence(__ATOMIC_SEQ_CST);o32(r,n<60?60:n);slot=(slot+1)&3;tx++;}
void nic_poll(void){if(!ready)return;for(unsigned z=0;z<8&&!(i8(0x37)&1);z++){volatile unsigned char*b=(void*)(dma+pos);__atomic_thread_fence(__ATOMIC_ACQUIRE);unsigned status=b[0]|b[1]<<8,len=b[2]|b[3]<<8;if(len==0xfff0)return;if(!(status&1)||len<18||len>1522){/* fail closed on corrupt RX, no reuse of live DMA */o8(0x37,0);ready=0;return;}unsigned char frame[1518];for(unsigned i=0;i<len-4;i++)frame[i]=b[i+4];rx++;unsigned n=net_reply(frame,len-4,mac,ip);if(n)send(frame,n);pos=(pos+len+4+3)&~3u;pos&=8191;o16(0x38,(uint16_t)(pos-16));o16(0x3e,0xffff);}}
#endif
