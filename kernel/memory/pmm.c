#include "pmm.h"
#define MASK (PMM_PAGE-1)
static void erase(Pmm *p,unsigned i){for(unsigned j=i+1;j<p->n;j++)p->r[j-1]=p->r[j];p->n--;}
static int insert(Pmm*p,unsigned i,PmmRange r){if(p->n==PMM_MAX_RANGES)return 0;for(unsigned j=p->n;j>i;j--)p->r[j]=p->r[j-1];p->r[i]=r;p->n++;return 1;}
/* Union free firmware ranges before subtracting all non-usable regions. */
static int add(Pmm*p,uint64_t b,uint64_t e){unsigned i=0;while(i<p->n&&p->r[i].end<b)i++;while(i<p->n&&p->r[i].base<=e){if(p->r[i].base<b)b=p->r[i].base;if(p->r[i].end>e)e=p->r[i].end;erase(p,i);}return insert(p,i,(PmmRange){b,e,0});}
static uint64_t up(uint64_t a){return a>UINT64_MAX-MASK?UINT64_MAX:(a+MASK)&~MASK;}
static uint64_t endof(uint64_t b,uint64_t n){return n>UINT64_MAX-b?UINT64_MAX:b+n;}
int pmm_reserve(Pmm*p,uint64_t base,uint64_t length){if(!length)return 1;uint64_t b=base&~MASK,e=up(endof(base,length));if(e<=b)return 0;
    for(unsigned i=0;i<p->n;i++){PmmRange r=p->r[i];if(r.end<=b||r.base>=e)continue;if(r.used||(r.base<b&&r.end>e&&p->n==PMM_MAX_RANGES))return 0;}
    for(unsigned i=0;i<p->n;){PmmRange r=p->r[i];if(r.end<=b||r.base>=e){i++;continue;}if(b<=r.base&&e>=r.end){erase(p,i);continue;}if(b<=r.base)p->r[i].base=e;else if(e>=r.end)p->r[i].end=b;else{p->r[i].end=b;insert(p,i+1,(PmmRange){e,r.end,0});i++;}i++;}return 1;
}
int pmm_init(Pmm*p,const PmmRegion*m,unsigned n,uint64_t lo,uint64_t hi){p->n=0;p->usable=0;lo=up(lo);hi&=~MASK;if(lo<PMM_PAGE)lo=PMM_PAGE;if(lo>=hi||!m||!n||n>PMM_MAX_RANGES)return 0;
    for(unsigned i=0;i<n;i++){if(!m[i].usable||!m[i].length)continue;uint64_t b=up(m[i].base),e=endof(m[i].base,m[i].length)&~MASK;if(b<lo)b=lo;if(e>hi)e=hi;if(b<e&&!add(p,b,e))goto fail;}
    for(unsigned i=0;i<n;i++)if(!m[i].usable&&!pmm_reserve(p,m[i].base,m[i].length))goto fail;
    for(unsigned i=0;i<p->n;i++)p->usable+=p->r[i].end-p->r[i].base;
    return p->n!=0;
fail:p->n=0;p->usable=0;return 0;
}
uint64_t pmm_alloc(Pmm*p,uint64_t pages){if(!pages||pages>UINT64_MAX/PMM_PAGE)return 0;uint64_t bytes=pages*PMM_PAGE;for(unsigned i=0;i<p->n;i++){PmmRange r=p->r[i];if(r.used||r.end-r.base<bytes)continue;if(r.end-r.base>bytes&&!insert(p,i+1,(PmmRange){r.base+bytes,r.end,0}))continue;p->r[i]=(PmmRange){r.base,r.base+bytes,1};return r.base;}return 0;}
int pmm_free(Pmm*p,uint64_t base,uint64_t pages){if(!pages||pages>UINT64_MAX/PMM_PAGE)return 0;for(unsigned i=0;i<p->n;i++){PmmRange r=p->r[i];if(!r.used||r.base!=base||r.end-r.base!=pages*PMM_PAGE)continue;p->r[i].used=0;if(i&& !p->r[i-1].used&&p->r[i-1].end==base){p->r[i-1].end=r.end;erase(p,i);i--;}if(i+1<p->n&&!p->r[i+1].used&&p->r[i].end==p->r[i+1].base){p->r[i].end=p->r[i+1].end;erase(p,i+1);}return 1;}return 0;}
PmmStats pmm_stats(const Pmm*p){PmmStats s={p->usable,0,0,0};for(unsigned i=0;i<p->n;i++){uint64_t n=p->r[i].end-p->r[i].base;if(p->r[i].used)s.allocated+=n;else s.free+=n;}s.reserved=s.usable-s.free-s.allocated;return s;}
int pmm_selftest(Pmm*p){PmmStats s=pmm_stats(p);uint64_t a=pmm_alloc(p,1),b=pmm_alloc(p,2);int ok=a&&b&&a!=b&&!pmm_free(p,b,1)&&!pmm_reserve(p,a,1);if(a&&!pmm_free(p,a,1))ok=0;if(b&&!pmm_free(p,b,2))ok=0;if(a&&pmm_free(p,a,1))ok=0;PmmStats t=pmm_stats(p);return ok&&t.free==s.free&&t.allocated==s.allocated&&t.reserved==s.reserved;}
