#include "pmm.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static Pmm p;
static void invariant(void){PmmStats s=pmm_stats(&p);assert(s.usable==s.reserved+s.free+s.allocated);for(unsigned i=0;i<p.n;i++){PmmRange r=p.r[i];assert(r.base%PMM_PAGE==0&&r.end%PMM_PAGE==0&&r.end>r.base);if(i){assert(p.r[i-1].end<=r.base);assert(p.r[i-1].used||r.used||p.r[i-1].end!=r.base);}}}
int main(void){
    const PmmRegion m[]={{0x1000,0x9000,1},{0x5000,0x9000,1},{0x6001,1,0},{0x30000,0x8000,1},{UINT64_MAX-3,32,1},{0x70000,0,1}};
    assert(pmm_init(&p,m,6,0x1000,0x34000));assert(pmm_stats(&p).usable==16*PMM_PAGE);assert(pmm_reserve(&p,0x2001,0x1000));assert(pmm_stats(&p).reserved==2*PMM_PAGE);assert(pmm_reserve(&p,0x2001,0x1000));assert(pmm_selftest(&p));invariant();
    uint64_t a=pmm_alloc(&p,1);assert(a==0x1000);assert(!pmm_reserve(&p,a+1,1));assert(!pmm_free(&p,a,2));assert(!pmm_free(&p,a+1,1));assert(pmm_free(&p,a,1));assert(!pmm_free(&p,a,1));assert(!pmm_alloc(&p,0));assert(!pmm_alloc(&p,UINT64_MAX));assert(!pmm_alloc(&p,100));invariant();
    puts("PASS firmware overlap, clipping, unaligned reservations, invalid free and exhaustion");
    PmmRegion big={0x100000,1024*PMM_PAGE,1};assert(pmm_init(&p,&big,1,0,0x10000000));uint64_t addr[256]={0},count[256]={0};unsigned seed=7;
    for(unsigned j=0;j<20000;j++){seed=seed*1664525u+1013904223u;unsigned i=(seed>>16)%256;if(addr[i]){assert(pmm_free(&p,addr[i],count[i]));addr[i]=0;}else{count[i]=(seed%17)+1;addr[i]=pmm_alloc(&p,count[i]);if(addr[i])for(unsigned k=0;k<256;k++)if(k!=i&&addr[k])assert(addr[i]+count[i]*PMM_PAGE<=addr[k]||addr[k]+count[k]*PMM_PAGE<=addr[i]);}invariant();}
    for(unsigned i=0;i<256;i++){if(addr[i])assert(pmm_free(&p,addr[i],count[i]));}
    assert(p.n==1&&pmm_stats(&p).free==big.length);assert(pmm_alloc(&p,1024)==big.base);assert(!pmm_alloc(&p,1));assert(pmm_free(&p,big.base,1024));invariant();
    puts("PASS 20,000 allocation/free operations, no overlap, descriptor exhaustion, full coalescing");
    for(unsigned i=0;i<PMM_MAX_RANGES-1;i++)assert(pmm_alloc(&p,1)==big.base+i*PMM_PAGE);
    assert(p.n==PMM_MAX_RANGES&&!pmm_alloc(&p,1));invariant();
    assert(!pmm_reserve(&p,big.base+512*PMM_PAGE,PMM_PAGE));invariant();
    for(unsigned i=0;i<PMM_MAX_RANGES-1;i++)assert(pmm_free(&p,big.base+i*PMM_PAGE,1));
    assert(p.n==1&&pmm_stats(&p).free==big.length);invariant();
    puts("PASS descriptor limit fails safely and recovers");
    static PmmRange expanded[4096];PmmRegion high[]={{0x100000,0x200000,1},{1ULL<<32,64ULL<<30,1}};
    assert(pmm_init(&p,high,2,0,128ULL<<30));assert(pmm_expand(&p,expanded,4096));
    uint64_t h=pmm_alloc_between(&p,2,(1ULL<<32)+4096,128ULL<<30);assert(h==(1ULL<<32)+4096);assert(pmm_free(&p,h,2));
    assert(!pmm_alloc_between(&p,513,0,1ULL<<32));
    for(unsigned i=0;i<2048;i++)assert(pmm_alloc_between(&p,1,1ULL<<32,128ULL<<30)==(1ULL<<32)+i*PMM_PAGE);
    for(unsigned i=0;i<2048;i++)assert(pmm_free(&p,(1ULL<<32)+i*PMM_PAGE,1));
    assert(p.n==2&&pmm_stats(&p).free==high[0].length+high[1].length);invariant();puts("PASS 64 GiB high range, bounded DMA allocations, 2048 live extents and coalescing");
    return 0;
}
