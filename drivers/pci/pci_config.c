#include "discovery.h"
/* PCI configuration mechanism #1 uses a single shared address/data pair.
 * Keep the whole transaction under one lock with local interrupts masked.
 * PCI config access from NMI or while holding this lock is not supported. */
#if defined(AICORE_PCI_CONFIG_TEST)
extern unsigned long pci_test_irq_save(void);
extern void pci_test_irq_restore(unsigned long);
extern void pci_test_out32(uint16_t,uint32_t);
extern uint32_t pci_test_in32(uint16_t);
extern void pci_test_out16(uint16_t,uint16_t);
static unsigned long irq_save(void){return pci_test_irq_save();}
static void irq_restore(unsigned long f){pci_test_irq_restore(f);}
static void out32(uint16_t p,uint32_t v){pci_test_out32(p,v);}
static uint32_t in32(uint16_t p){return pci_test_in32(p);}
static void out16(uint16_t p,uint16_t v){pci_test_out16(p,v);}
#elif defined(__aarch64__)
uint32_t pci_read32(unsigned b,unsigned d,unsigned f,unsigned r){(void)b;(void)d;(void)f;(void)r;return ~0u;}
void pci_write32(unsigned b,unsigned d,unsigned f,unsigned r,uint32_t v){(void)b;(void)d;(void)f;(void)r;(void)v;}
int pci_update_command(unsigned b,unsigned d,unsigned f,uint16_t set,uint16_t clear){(void)b;(void)d;(void)f;(void)set;(void)clear;return 0;}
#else
static unsigned long irq_save(void){unsigned long f;__asm__ volatile("pushfq; popq %0; cli":"=r"(f)::"memory");return f;}
static void irq_restore(unsigned long f){if(f&(1ul<<9))__asm__ volatile("sti":::"memory");}
static void out32(uint16_t p,uint32_t v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p):"memory");}
static uint32_t in32(uint16_t p){uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p):"memory");return v;}
static void out16(uint16_t p,uint16_t v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p):"memory");}
#endif
#if defined(AICORE_PCI_CONFIG_TEST) || !defined(__aarch64__)
static unsigned config_lock;
static unsigned long acquire(void){unsigned long f=irq_save();while(__atomic_exchange_n(&config_lock,1,__ATOMIC_ACQUIRE))while(__atomic_load_n(&config_lock,__ATOMIC_RELAXED)){
#if !defined(AICORE_PCI_CONFIG_TEST) && !defined(__aarch64__)
 __asm__ volatile("pause");
#endif
 }return f;}
static void release(unsigned long f){__atomic_store_n(&config_lock,0,__ATOMIC_RELEASE);irq_restore(f);}
static int valid(unsigned b,unsigned d,unsigned f,unsigned r){return b<=255&&d<=31&&f<=7&&r<=252&&!(r&3);}
static uint32_t address(unsigned b,unsigned d,unsigned f,unsigned r){return 0x80000000u|(b<<16)|(d<<11)|(f<<8)|r;}
uint32_t pci_read32(unsigned b,unsigned d,unsigned f,unsigned r){
 if(!valid(b,d,f,r))return ~0u;
 unsigned long flags=acquire();out32(0xcf8,address(b,d,f,r));uint32_t v=in32(0xcfc);release(flags);return v;
}
void pci_write32(unsigned b,unsigned d,unsigned f,unsigned r,uint32_t v){
 if(!valid(b,d,f,r))return;
 unsigned long flags=acquire();out32(0xcf8,address(b,d,f,r));out32(0xcfc,v);release(flags);
}
int pci_update_command(unsigned b,unsigned d,unsigned f,uint16_t set,uint16_t clear){
 if(!valid(b,d,f,0))return 0;
 unsigned long flags=acquire();out32(0xcf8,address(b,d,f,0));
 if((in32(0xcfc)&0xffffu)==0xffffu){release(flags);return 0;}
 out32(0xcf8,address(b,d,f,4));uint32_t value=in32(0xcfc);
 if(value==UINT32_MAX){release(flags);return 0;}
 uint16_t old=(uint16_t)value;
 /* A word write does not clear W1C bits in the adjacent PCI Status word. */
 out16(0xcfc,(uint16_t)((old&~clear)|set));release(flags);return 1;
}
#endif
