#ifndef HOST_POOL_H
#define HOST_POOL_H
#include "pool.h"
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <time.h>
#include <stdio.h>
static void *host_worker(void *v){pool_worker((unsigned)(uintptr_t)v);return 0;}
static double host_now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static void host_pool(unsigned n){if(n<1||n>AI_MAX_CORES){fprintf(stderr,"Invalid thread count\n");exit(2);}for(unsigned i=1;i<n;i++){pthread_t t;if(pthread_create(&t,0,host_worker,(void*)(uintptr_t)i)){fprintf(stderr,"pthread_create failed\n");exit(2);}pthread_detach(t);}double deadline=host_now()+5;while(pool_ready()!=n-1){if(host_now()>deadline){fprintf(stderr,"workers not ready\n");exit(2);}sched_yield();}pool_enable(n);if(pool_count()!=n)exit(2);}
#endif
