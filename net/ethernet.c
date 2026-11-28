#include "ethernet.h"
static unsigned be(const unsigned char*p){return (unsigned)p[0]<<8|p[1];}
static void put(unsigned char*p,unsigned v){p[0]=v>>8;p[1]=v;}
static int eq(const unsigned char*a,const unsigned char*b,unsigned n){while(n--)if(*a++!=*b++)return 0;return 1;}
static void copy(unsigned char*a,const unsigned char*b,unsigned n){while(n--)*a++=*b++;}
uint16_t net_checksum(const void*v,size_t n){const unsigned char*p=v;uint32_t s=0;while(n>=2){s+=be(p);p+=2;n-=2;s=(s&65535)+(s>>16);}if(n)s+=(unsigned)*p<<8;while(s>>16)s=(s&65535)+(s>>16);return (uint16_t)~s;}
size_t net_reply(unsigned char*f,size_t n,const unsigned char mac[6],const unsigned char ip[4]){if(n<14)return 0;static const unsigned char bc[]={255,255,255,255,255,255};unsigned type=be(f+12);if(!eq(f,mac,6)&&!(type==0x806&&eq(f,bc,6)))return 0;
    unsigned char *p=f+14;if(type==0x806){if(n<42||be(p)!=1||be(p+2)!=0x800||p[4]!=6||p[5]!=4||be(p+6)!=1||!eq(p+24,ip,4)||!eq(p+8,f+6,6))return 0;copy(f,f+6,6);copy(f+6,mac,6);put(p+6,2);copy(p+18,p+8,6);copy(p+24,p+14,4);copy(p+8,mac,6);copy(p+14,ip,4);return 42;}
    if(type!=0x800||n<42||p[0]!=0x45||p[9]!=1||(be(p+6)&0xbfff)||!eq(p+16,ip,4)||net_checksum(p,20))return 0;
    unsigned len=be(p+2);if(len<28||len>n-14||p[20]!=8||p[21]||net_checksum(p+20,len-20))return 0;copy(f,f+6,6);copy(f+6,mac,6);copy(p+16,p+12,4);copy(p+12,ip,4);p[8]=64;put(p+10,0);put(p+10,net_checksum(p,20));p[20]=0;put(p+22,0);put(p+22,net_checksum(p+20,len-20));return len+14;}

/* TCP/UDP pseudo-header checksum, IPv4 only. */
uint16_t net_l4_checksum(const unsigned char src[4],const unsigned char dst[4],unsigned proto,const unsigned char*p,size_t n){uint32_t s=be(src)+be(src+2)+be(dst)+be(dst+2)+proto+(unsigned)n;while(n>=2){s+=be(p);p+=2;n-=2;s=(s&65535)+(s>>16);}if(n)s+=(unsigned)*p<<8;while(s>>16)s=(s&65535)+(s>>16);return (uint16_t)~s;}
