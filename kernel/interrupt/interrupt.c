#include "interrupt.h"
#include "uefi_boot.h"
static volatile unsigned breaks,timer,ready;
unsigned interrupt_ready(void){return ready;}
unsigned interrupt_breakpoints(void){return breaks;}
unsigned interrupt_timer_ticks(void){return timer;}
#ifdef __aarch64__
void arm_exception(uint64_t kind,uint64_t esr,uint64_t *pc,uint64_t far){
    /* Only our explicit test BRK can resume; unexpected exceptions halt. */
    if(kind==4 && (esr>>26)==0x3c && (esr&0xffff)==0x471){breaks++;*pc+=4;return;}
    exception_report(kind,esr,*pc,far);for(;;)__asm__ volatile("msr daifset,#15; wfe");
}
int interrupt_init(void){__asm__ volatile("brk #0x471" ::: "memory");return ready=(breaks==1);}
#else
extern uintptr_t x86_vectors[];
struct __attribute__((packed)) Gate{uint16_t low,sel;uint8_t ist,flags;uint16_t mid;uint32_t high,zero;};
struct __attribute__((packed)) Idtr{uint16_t size;uintptr_t base;};
static struct Gate *uefi_idt(void){extern unsigned char uefi_idt_storage[] __attribute__((weak));return (struct Gate*)uefi_idt_storage;}
/* Fixed low page below kernel, previously unused and reserved by PMM. */
static inline void out(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
void x86_exception(uint64_t *f){uint64_t v=f[0];if(v==3){breaks++;return;}if(v==32){timer++;out(0x20,0x20);return;}if(v==255)return;uint64_t addr=0;if(v==14)__asm__ volatile("mov %%cr2,%0":"=r"(addr));exception_report(v,f[1],f[2],addr);for(;;)__asm__ volatile("cli; hlt");}
static void gate(volatile struct Gate *g,uintptr_t addr){*g=(struct Gate){addr,0x18,0,0x8e,addr>>16,addr>>32,0};}
int interrupt_init(void){unsigned short cs;__asm__("mov %%cs,%0":"=r"(cs));if(cs&3)return -1;
    volatile struct Gate *idt=uefi_boot?uefi_idt():(void*)0x7000;if(!idt)return 0;for(unsigned i=0;i<256;i++)gate(&idt[i],x86_vectors[33]);for(unsigned i=0;i<33;i++)gate(&idt[i],x86_vectors[i]);gate(&idt[255],x86_vectors[34]);struct Idtr d={4095,(uintptr_t)idt};__asm__ volatile("lidt %0; int3"::"m"(d):"memory");
    if(uefi_boot)return ready=(breaks==1);
    /* Remap PIC, mask all but PIT. Keep IF off after bounded test; APs remain masked. */
    out(0x21,0xff);out(0xa1,0xff);out(0x20,0x11);out(0xa0,0x11);out(0x21,32);out(0xa1,40);out(0x21,4);out(0xa1,2);out(0x21,1);out(0xa1,1);out(0x21,0xfe);out(0xa1,0xff);out(0x43,0x34);out(0x40,0x9c);out(0x40,0x2e);
    __asm__ volatile("sti":::"memory");for(unsigned i=0;i<10000000&&!timer;i++)__asm__ volatile("pause");__asm__ volatile("cli":::"memory");out(0x21,0xff);return ready=(breaks==1&&timer>0);
}
#endif
