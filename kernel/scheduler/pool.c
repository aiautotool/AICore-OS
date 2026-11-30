#include "pool.h"
static unsigned ready,epoch,done,count=1;
static struct {PoolRowsFn fn;void *ctx;size_t rows;} job;
static inline void pause_cpu(void){
#ifdef __aarch64__
__asm__ volatile("yield" ::: "memory");
#else
__asm__ volatile("pause" ::: "memory");
#endif
}
unsigned pool_ready(void){return __atomic_load_n(&ready,__ATOMIC_ACQUIRE);}
unsigned pool_count(void){return count;}
static void slice(unsigned i){size_t a=job.rows*i/count,b=job.rows*(i+1)/count;job.fn(job.ctx,a,b);}
void pool_worker(unsigned i){unsigned last=0;__atomic_add_fetch(&ready,1,__ATOMIC_ACQ_REL);for(;;){unsigned e;while((e=__atomic_load_n(&epoch,__ATOMIC_ACQUIRE))==last)pause_cpu();last=e;if(i<count)slice(i);__atomic_add_fetch(&done,1,__ATOMIC_ACQ_REL);}}
void pool_enable(unsigned n){if(n>1&&n<=AI_MAX_CORES&&pool_ready()==n-1){count=n;q8_set_matvec(pool_matvec);}}
void pool_rows(size_t rows,PoolRowsFn fn,void *ctx){if(count==1||rows<count*16){fn(ctx,0,rows);return;}job.fn=fn;job.ctx=ctx;job.rows=rows;__atomic_store_n(&done,0,__ATOMIC_RELAXED);__atomic_add_fetch(&epoch,1,__ATOMIC_RELEASE);slice(0);while(__atomic_load_n(&done,__ATOMIC_ACQUIRE)!=count-1)pause_cpu();}
typedef struct {const Q8*w,*x;float*y;size_t cols;Dot32 dot;} Q8Job;
static void q8_slice(void*v,size_t a,size_t b){Q8Job*j=v;q8_matvec_local(j->w+a*(j->cols/32),j->x,j->y+a,b-a,j->cols,j->dot);}
void pool_matvec(const Q8*w,const Q8*x,float*y,size_t rows,size_t cols,Dot32 dot){if(rows*cols<65536){q8_matvec_local(w,x,y,rows,cols,dot);return;}Q8Job j={w,x,y,cols,dot};pool_rows(rows,q8_slice,&j);}
