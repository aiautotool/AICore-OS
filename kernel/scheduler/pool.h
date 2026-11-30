#ifndef AI_POOL_H
#define AI_POOL_H
#include "q8.h"
#define AI_MAX_CORES 32u
/* Single submitting CPU, persistent workers, one in-flight job. */
void pool_worker(unsigned index) __attribute__((noreturn));
unsigned pool_ready(void);
void pool_enable(unsigned count);
unsigned pool_count(void);
typedef void (*PoolRowsFn)(void *,size_t,size_t);
void pool_rows(size_t rows,PoolRowsFn fn,void *ctx);
void pool_matvec(const Q8*,const Q8*,float*,size_t,size_t,Dot32);
#endif
