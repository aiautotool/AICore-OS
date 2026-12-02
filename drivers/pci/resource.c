#include "resource.h"
/* Derived from read-only validation developed on v1.2-polish (76e980d).
 * Ownership, PCI transactions, DMA and MMIO access are deliberately separate. */
int pci_memory_bar_decode(uint32_t low,uint32_t high,uint64_t *base){
 if(!base||low==UINT32_MAX||(low&1u))return 0;
 unsigned type=(low>>1)&3u;
 if(type!=0&&type!=2)return 0;
 uint64_t addr=(uint64_t)(low&~15u);
 if(type==2)addr|=(uint64_t)high<<32;
 if(!addr)return 0;
 *base=addr;return 1;
}
int pci_memory_bar_aperture(uint32_t low,uint32_t high,uint32_t mask_low,
                            uint32_t mask_high,uint64_t *base,uint64_t *size){
 uint64_t addr;
 if(!base||!size||base==size||!pci_memory_bar_decode(low,high,&addr))return 0;
 if((mask_low&15u)!=(low&15u))return 0;
 unsigned wide=((low>>1)&3u)==2;
 uint64_t mask=(uint64_t)(mask_low&~15u);
 if(wide)mask|=(uint64_t)mask_high<<32;
 else mask|=0xffffffff00000000ULL;
 uint64_t n=~mask+1;
 /* Require a representable exclusive end, not only the final byte. */
 if(!n||n<16||(n&(n-1))||(addr&(n-1))||mask!=~(n-1)||addr>UINT64_MAX-n)return 0;
 if(!wide&&(n>0x100000000ULL||addr+n>0x100000000ULL))return 0;
 *base=addr;*size=n;return 1;
}
int xhci_layout_decode(uint64_t aperture,uint32_t cap,uint32_t hcs1,
                       uint32_t dboff,uint32_t rtsoff,XhciLayout *out){
 unsigned op=cap&255u,slots=hcs1&255u,ports=hcs1>>24,intr=(hcs1>>8)&2047u;
 uint32_t db=dboff&~3u,rt=rtsoff&~31u;
 uint64_t op_end=(uint64_t)op+0x400u+16u*ports;
 uint64_t db_end=(uint64_t)db+4u*(slots+1u);
 uint64_t rt_end=(uint64_t)rt+0x20u+32u*intr;
 if(!out||op<0x20u||(op&3u)||!slots||!ports||!intr||
    cap==UINT32_MAX||hcs1==UINT32_MAX||(dboff&3u)||(rtsoff&31u)||
    db<op_end||rt<op_end||op_end>aperture||db_end>aperture||rt_end>aperture||
    ((uint64_t)db<rt_end&&(uint64_t)rt<db_end))return 0;
 *out=(XhciLayout){op,db,rt,slots,ports,intr};return 1;
}
