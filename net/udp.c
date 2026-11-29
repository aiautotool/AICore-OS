#include "udp.h"
#include "ethernet.h"
static unsigned r(const unsigned char*p){return (unsigned)p[0]<<8|p[1];}
static void w(unsigned char*p,unsigned n){p[0]=n>>8;p[1]=n;}
int udp_decode(UdpDatagram*d,const unsigned char src[4],const unsigned char dst[4],const unsigned char*p,size_t n){if(!d||!p||n<8||n>65515||r(p+4)!=n||!r(p+2)||(r(p+6)&&net_l4_checksum(src,dst,17,p,n)))return 0;*d=(UdpDatagram){r(p),r(p+2),p+8,n-8};return 1;}
size_t udp_encode(unsigned char*p,size_t cap,const unsigned char src[4],const unsigned char dst[4],uint16_t sport,uint16_t dport,const void*v,size_t n){if(!p||!dport||n>65507||cap<n+8||(!v&&n))return 0;w(p,sport);w(p+2,dport);w(p+4,n+8);w(p+6,0);const unsigned char*b=v;for(size_t i=0;i<n;i++)p[8+i]=b[i];unsigned c=net_l4_checksum(src,dst,17,p,n+8);w(p+6,c?c:65535);return n+8;}
