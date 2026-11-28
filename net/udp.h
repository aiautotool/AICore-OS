#ifndef AICORE_UDP_H
#define AICORE_UDP_H
#include <stddef.h>
#include <stdint.h>
typedef struct {uint16_t src,dst;const unsigned char *data;size_t size;} UdpDatagram;
/* IPv4 payload only. Caller validates IP and demultiplexes addresses. */
int udp_decode(UdpDatagram*,const unsigned char src[4],const unsigned char dst[4],const unsigned char*,size_t);
size_t udp_encode(unsigned char*,size_t,const unsigned char src[4],const unsigned char dst[4],uint16_t,uint16_t,const void*,size_t);
#endif
