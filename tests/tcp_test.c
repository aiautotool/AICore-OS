#include "tcp.h"
#include "udp.h"
#include "ethernet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const unsigned char mac[]={0x52,0x54,0,0x12,0x34,0x56}, peer[]={2,0,0,0,0,1}, ip[]={10,0,2,15}, src[]={10,0,2,2};
static unsigned char buf[1600], payload[4096];
static uint32_t client,server,pending;static unsigned received,syns,drop,transmits,fin,requests;static uint64_t ticks;
static unsigned r16(const unsigned char*p){return p[0]*256u+p[1];}
static uint32_t r32(const unsigned char*p){return ((uint32_t)r16(p)<<16)|r16(p+2);}
static void w16(unsigned char*p,unsigned v){p[0]=v>>8;p[1]=v;}
static void w32(unsigned char*p,uint32_t v){w16(p,v>>16);w16(p+2,v);}
static void input(uint32_t seq,uint32_t ack,unsigned flags,const char*d,unsigned n,int corrupt){memset(buf,0,sizeof buf);memcpy(buf,mac,6);memcpy(buf+6,peer,6);w16(buf+12,0x800);unsigned char*h=buf+14,*t=h+20;h[0]=0x45;w16(h+2,40+n);h[8]=64;h[9]=6;memcpy(h+12,src,4);memcpy(h+16,ip,4);w16(h+10,net_checksum(h,20));w16(t,50000);w16(t+2,8080);w32(t+4,seq);w32(t+8,ack);t[12]=0x50;t[13]=flags;w16(t+14,4096);if(n)memcpy(t+20,d,n);w16(t+16,net_l4_checksum(src,ip,6,t,20+n));if(corrupt)t[16]^=1;tcp_input(buf,54+n);}
static int send_frame(const unsigned char*f,unsigned n){assert(n>=54);assert(net_checksum(f+14,20)==0);assert(net_l4_checksum(ip,src,6,f+34,n-34)==0);unsigned flags=f[47],bytes=n-54;uint32_t seq=r32(f+38);if(flags&2){server=seq+1;syns++;return 1;}if(bytes){transmits++;if(drop){drop=0;return 1;}assert(seq==server);assert(bytes<=536);memcpy(payload+received,f+54,bytes);received+=bytes;server+=bytes;pending=server;}else if(flags&1){assert(seq==server);server++;pending=server;fin++;}return 1;}
static uint64_t clock_ticks(void){return ticks;}
static void pump(void){ticks+=100;if(pending){uint32_t p=pending;pending=0;input(client,p,16,0,0,0);}}
void rest_network_request(const unsigned char*p,size_t n,void(*w)(unsigned char),void(*flush)(void)){static const char expect[]="GET / HTTP/1.1\r\nHost: local\r\n\r\n";assert(n==sizeof expect-1&&!memcmp(p,expect,n));requests++;for(unsigned i=0;i<1500;i++)w('A'+i%26);flush();}
int main(void){tcp_init(mac,ip,send_frame,pump,clock_ticks,1000);client=0xfffffffe;input(client,0,2,0,0,1);assert(!syns);input(client,0,2,0,0,0);client++;assert(syns==1);input(client-1,0,2,0,0,0);assert(syns==2);input(client,server,16,0,0,0);assert(tcp_connections()==1);const char*a="GET / HTTP/1.1\r\n",*b="Host: local\r\n\r\n";unsigned an=strlen(a),bn=strlen(b);input(client+an,server,24,b,bn,0);tcp_service();assert(!requests);input(client,server,24,a,an,0);input(client,server,24,a,an,0);client+=an;tcp_service();assert(!requests);input(client,server,24,b,bn,1);tcp_service();assert(!requests);input(client,server,24,b,bn,0);client+=bn;drop=1;tcp_service();assert(requests==1&&received==1500&&fin==1&&tcp_retries()==1&&transmits>=4);for(unsigned i=0;i<received;i++)assert(payload[i]=='A'+i%26);input(1234,0,2,0,0,0);assert(syns==3);puts("PASS TCP handshake, duplicate SYN/data, out-of-order, checksum, sequence wrap, MSS, retransmission, FIN and reconnect");
 unsigned char u[100];UdpDatagram d;assert(udp_encode(u,sizeof u,src,ip,53,1234,"abc",3)==11);assert(udp_decode(&d,src,ip,u,11)&&d.src==53&&d.dst==1234&&d.size==3&&!memcmp(d.data,"abc",3));u[10]^=1;assert(!udp_decode(&d,src,ip,u,11));assert(!udp_decode(&d,src,ip,u,10));assert(!udp_encode(u,9,src,ip,53,1234,"abc",3));puts("PASS UDP lengths, odd-byte checksum and corruption rejection");return 0;}
