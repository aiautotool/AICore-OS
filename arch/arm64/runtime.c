#include <stddef.h>
/* Compiler-generated memory intrinsics; no libc dependency. */
void *memset(void *p,int v,size_t n){unsigned char *d=p;while(n--)*d++=(unsigned char)v;return p;}
void *memcpy(void *p,const void *s,size_t n){unsigned char*d=p;const unsigned char*a=s;while(n--)*d++=*a++;return p;}
void *memmove(void *p,const void*s,size_t n){unsigned char*d=p;const unsigned char*a=s;if(d<a){for(size_t i=0;i<n;i++)d[i]=a[i];}else while(n){--n;d[n]=a[n];}return p;}
