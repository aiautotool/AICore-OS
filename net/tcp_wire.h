#ifndef AICORE_TCP_WIRE_H
#define AICORE_TCP_WIRE_H
#include <stdint.h>
#include <stddef.h>
#include "ethernet.h"
/* Stateless TCP wire codec for independent client sockets. IPv4 only. */
typedef struct {
 uint16_t source, destination, window;
 uint32_t sequence, acknowledgment;
 unsigned flags;
 const unsigned char *payload;
 size_t length;
} TcpWire;
static inline uint16_t tw_r16(const unsigned char *p){return (uint16_t)((unsigned)p[0]<<8|p[1]);}
static inline uint32_t tw_r32(const unsigned char *p){return (uint32_t)tw_r16(p)<<16|tw_r16(p+2);}
static inline void tw_w16(unsigned char *p,uint16_t v){p[0]=v>>8;p[1]=v;}
static inline void tw_w32(unsigned char *p,uint32_t v){tw_w16(p,v>>16);tw_w16(p+2,v);}
static inline int tcp_wire_decode(TcpWire *s,const unsigned char src[4],const unsigned char dst[4],const unsigned char *p,size_t n){
 if(!s||!src||!dst||!p||n<20||n>65515)return 0;
 size_t h=(size_t)(p[12]>>4)*4;
 if(h<20||h>n||!tw_r16(p)||!tw_r16(p+2)||net_l4_checksum(src,dst,6,p,n))return 0;
 *s=(TcpWire){tw_r16(p),tw_r16(p+2),tw_r16(p+14),tw_r32(p+4),tw_r32(p+8),p[13],p+h,n-h};
 return 1;
}
static inline size_t tcp_wire_encode(unsigned char *p,size_t cap,const unsigned char src[4],const unsigned char dst[4],const TcpWire *s){
 if(!p||!src||!dst||!s||!s->source||!s->destination||s->flags>255||s->length>65495||cap<20+s->length||(!s->payload&&s->length))return 0;
 for(unsigned i=0;i<20;i++)p[i]=0;
 tw_w16(p,s->source);tw_w16(p+2,s->destination);tw_w32(p+4,s->sequence);tw_w32(p+8,s->acknowledgment);
 p[12]=0x50;p[13]=(unsigned char)s->flags;tw_w16(p+14,s->window);
 for(size_t i=0;i<s->length;i++)p[20+i]=s->payload[i];
 tw_w16(p+16,net_l4_checksum(src,dst,6,p,20+s->length));
 return 20+s->length;
}
#endif
