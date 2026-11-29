#include "vmm.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned char ram[8*1024*1024] __attribute__((aligned(4096)));
static Vmm v;
static Pmm p;
static uint64_t root;
static unsigned flushes;
static void flush(void){flushes++;}
int main(void){for(int arm=0;arm<=1;arm++){
 PmmRegion r={(uintptr_t)ram,sizeof ram,1};assert(pmm_init(&p,&r,1,r.base,r.base+r.length));root=0;assert(vmm_init(&v,&p,&root,arm,1,flush));assert(vmm_selftest(&v,0));
 void*a=vmm_alloc(&v,2*1024*1024+1);assert(a&&(uintptr_t)a==VMM_BASE);uint64_t pa=vmm_translate(&v,(uintptr_t)a);assert(pa&&vmm_translate(&v,(uintptr_t)a+2*1024*1024)==pa+2*1024*1024);assert(((unsigned char*)(uintptr_t)pa)[0]==0);uint64_t *pd=(void*)(uintptr_t)(root&VMM_ADDR);assert(pd[0]&&pd[1]);uint64_t *pt=(void*)(uintptr_t)(pd[0]&VMM_ADDR);assert((pt[0]&VMM_ADDR)==pa);assert(arm?((pt[0]&(3ULL<<53))==(3ULL<<53)):((pt[0]>>63)==1));
 void*b=vmm_alloc(&v,1);assert(b&&!vmm_free(&v,(char*)a+4096));assert(!vmm_alloc(&v,8*1024*1024));assert(!vmm_alloc(&v,0));assert(!vmm_alloc(&v,SIZE_MAX));assert(vmm_free(&v,a)&&!vmm_free(&v,a));assert(vmm_translate(&v,(uintptr_t)a)==0);assert(vmm_translate(&v,(uintptr_t)b));assert(vmm_free(&v,b)&&!root&&pmm_stats(&p).free==sizeof ram);
 /* Force failure after data allocation and directory allocation; reclaim both. */
 assert(pmm_init(&p,&r,1,r.base,r.base+2*PMM_PAGE));assert(vmm_init(&v,&p,&root,arm,1,flush));assert(!vmm_alloc(&v,1));assert(!root&&pmm_stats(&p).free==2*PMM_PAGE&&pmm_stats(&v.virt).free==VMM_SIZE);
 /* Fail on the second PT after mapping the first 512 pages. */
 assert(pmm_init(&p,&r,1,r.base,r.base+515*PMM_PAGE));assert(vmm_init(&v,&p,&root,arm,1,flush));assert(!vmm_alloc(&v,513*PMM_PAGE));assert(!root&&pmm_stats(&p).free==515*PMM_PAGE&&pmm_stats(&v.virt).free==VMM_SIZE);
 printf("PASS %s page-table encoding, cross-table allocation, exact free, NX, rollback and reclaim\n",arm?"ARM64":"x86-64");
 }assert(flushes);return 0;}
