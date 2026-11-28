#include "storage.h"
#include "pmm.h"
#ifdef __aarch64__
int nvme_open(BlockDevice*d,Pmm*p){(void)d;(void)p;return 0;}
#else
#include "discovery.h"
/* Experimental QEMU PCI NVMe, NSID 1, 512-byte LBA, read only. Polling,
   one outstanding command, one PRP page. Do not probe physical controllers. */
#define Q 8u
static volatile uint32_t *mmio;
static uintptr_t dma;
static unsigned stride,ready;
static uint64_t cap;
typedef struct {volatile uint32_t *sq,*cq;unsigned tail,head,phase,id;} Queue;
static Queue admin,io;
static unsigned r(unsigned n){return mmio[n/4];}
static void w(unsigned n,uint32_t v){mmio[n/4]=v;}
static void w64(unsigned n,uint64_t v){w(n,v);w(n+4,v>>32);}
static void fence(void){__atomic_thread_fence(__ATOMIC_SEQ_CST);}
static int wait_ready(unsigned yes){for(unsigned i=0;i<10000000;i++){unsigned v=r(0x1c);if(v&2)return 0;if((v&1)==yes)return 1;__asm__ volatile("pause");}return 0;}
static int submit(Queue*q,unsigned op,unsigned ns,uint64_t prp,unsigned c10,unsigned c11){volatile uint32_t*s=q->sq+16*q->tail;for(unsigned i=0;i<16;i++)s[i]=0;s[0]=op|(1u<<16);s[1]=ns;s[6]=prp;s[7]=prp>>32;s[10]=c10;s[11]=c11;fence();q->tail=(q->tail+1)%Q;w(0x1000+2*q->id*stride,q->tail);volatile uint32_t*c=q->cq+4*q->head;unsigned v=0;for(unsigned i=0;i<10000000;i++){v=c[3];if(((v>>16)&1)==q->phase)goto done;__asm__ volatile("pause");}return 0;
done:fence();int ok=(v&65535)==1&&!(v>>17)&&((c[2]>>16)&65535)==q->id;if(++q->head==Q){q->head=0;q->phase^=1;}w(0x1000+(2*q->id+1)*stride,q->head);return ok;}
static int read_one(void*c,uint64_t l,unsigned char*b){(void)c;if(!ready||l>=cap)return 0;if(!submit(&io,2,1,dma+4*4096,(unsigned)l,(unsigned)(l>>32))){ready=0;return 0;}volatile unsigned char*s=(void*)(dma+4*4096);for(unsigned i=0;i<512;i++)b[i]=s[i];return 1;}
int nvme_open(BlockDevice*d,Pmm*p){unsigned b,v,f;if(!pci_find(0x1b36,0x0010,&b,&v,&f))return 0;uint32_t bar=pci_read32(b,v,f,0x10);if((bar&1)||((bar&6)!=0&&(bar&6)!=4)||((bar&6)==4&&pci_read32(b,v,f,0x14)))return 0;uintptr_t a=bar&~15u;if(a<0xc0000000u||a>0xffffc000u||(a&0x3fff))return 0;volatile uint64_t *pd=(void*)0x6000;unsigned idx=(a>>21)&511;if(pd[idx]||((a&0x1fffff)+0x4000>0x200000))return 0;pd[idx]=(a&~0x1fffffULL)|0x9b;__asm__ volatile("invlpg (%0)"::"r"(a):"memory");mmio=(void*)a;uint32_t cmd=pci_read32(b,v,f,4);pci_write32(b,v,f,4,(cmd&65535)|6);uint64_t caps=r(0)|(uint64_t)r(4)<<32;stride=4u<<((caps>>32)&15);if((caps&65535)<Q-1||stride>1024||!(caps&(1ULL<<37))||((caps>>48)&15))return 0;w(0x14,0);if(!wait_ready(0))return 0;
 /* Prefer a 20 KiB range near the end of mapped free RAM, not the model base. */
 for(unsigned i=p->n;i--;){PmmRange z=p->r[i];if(!z.used&&z.end-z.base>=5*4096){dma=pmm_alloc_between(p,5,z.end-5*4096,z.end);if(dma)break;}}if(!dma)return 0;for(unsigned i=0;i<5*4096;i++)((volatile unsigned char*)dma)[i]=0;admin=(Queue){(void*)dma,(void*)(dma+4096),0,0,1,0};io=(Queue){(void*)(dma+8192),(void*)(dma+12288),0,0,1,1};w(0x0c,~0u);w(0x24,(Q-1)|((Q-1)<<16));w64(0x28,dma);w64(0x30,dma+4096);w(0x14,1|(6<<16)|(4<<20));if(!wait_ready(1))goto fail;
 if(!submit(&admin,6,1,dma+4*4096,0,0))goto fail;
 volatile unsigned char*ns=(void*)(dma+4*4096);unsigned format=ns[26]&15;if(format>ns[25]||ns[26]&0x10||ns[128+4*format]||ns[129+4*format]||ns[130+4*format]!=9)goto fail;cap=*(volatile uint64_t*)ns;if(!cap)goto fail;
 if(!submit(&admin,5,0,dma+12288,1|((Q-1)<<16),1)||!submit(&admin,1,0,dma+8192,1|((Q-1)<<16),1|(1<<16)))goto fail;
 ready=1;*d=(BlockDevice){read_one,0,cap,0,0,0};return 1;
fail:w(0x14,0);if(wait_ready(0))pmm_free(p,dma,5);return 0;}
#endif
