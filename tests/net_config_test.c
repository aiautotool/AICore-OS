#include "config.h"
#include "udp.h"
#include "ethernet.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static const unsigned char mac[]={0x52,0x54,0,0x12,0x34,0x56},peer[]={2,0,0,0,0,1},server[]={10,0,2,2},dns[]={10,0,2,3},offer[]={10,0,2,15},bc[]={255,255,255,255,255,255};
static unsigned char queued[1514];static unsigned qlen,disc,req,arp,queries,delivered,dns_mode;static uint64_t ticks;
static unsigned r16(const unsigned char*p){return p[0]*256u+p[1];}
static void w16(unsigned char*p,unsigned v){p[0]=v>>8;p[1]=v;}
static void response(const unsigned char*from,const unsigned char*to,const unsigned char*dest,unsigned sport,unsigned dport,const void*p,unsigned n){memset(queued,0,sizeof queued);memcpy(queued,dest,6);memcpy(queued+6,peer,6);w16(queued+12,0x800);unsigned char*h=queued+14;h[0]=0x45;w16(h+2,n+28);h[8]=64;h[9]=17;memcpy(h+12,from,4);memcpy(h+16,to,4);w16(h+10,net_checksum(h,20));assert(udp_encode(h+20,1480,from,to,sport,dport,p,n));qlen=42+n;}
static int tx(const unsigned char*f,unsigned n){assert(n>=42);if(r16(f+12)==0x806){arp++;memset(queued,0,42);memcpy(queued,mac,6);memcpy(queued+6,peer,6);w16(queued+12,0x806);unsigned char*p=queued+14;w16(p,1);w16(p+2,0x800);p[4]=6;p[5]=4;w16(p+6,2);memcpy(p+8,peer,6);memcpy(p+14,f+38,4);memcpy(p+18,mac,6);memcpy(p+24,net_ip,4);qlen=42;return 1;}
 UdpDatagram u;assert(net_checksum(f+14,20)==0&&udp_decode(&u,f+26,f+30,f+34,r16(f+16)-20));if(u.dst==67){assert(u.src==68&&u.size>=244);const unsigned char*p=u.data;unsigned type=p[242];assert(type==1||type==3);if(type==1)disc++;else req++;unsigned char d[300]={0};d[0]=2;d[1]=1;d[2]=6;memcpy(d+4,p+4,4);memcpy(d+16,offer,4);memcpy(d+28,mac,6);memcpy(d+236,"\x63\x82\x53\x63",4);unsigned i=240;unsigned char opts[]={53,1,type==1?2:5,54,4,10,0,2,2,1,4,255,255,255,0,3,4,10,0,2,2,6,4,10,0,2,3,51,4,0,0,0x0e,0x10,255};memcpy(d+i,opts,sizeof opts);response(server,bc,bc,67,68,d,sizeof d);return 1;}
 if(u.dst==53){queries++;assert(u.src==53000&&u.size<272);unsigned char d[300]={0};memcpy(d,u.data,u.size);d[2]=0x81;d[3]=0x80;
 if(dns_mode==0){d[7]=1;unsigned char rr[]={0xc0,12,0,1,0,1,0,0,0,60,0,4,192,0,2,7};memcpy(d+u.size,rr,sizeof rr);response(dns,offer,mac,53,53000,d,u.size+sizeof rr);}
 else {d[7]=2;unsigned char rr[]={0xc0,12,0,5,0,1,0,0,0,60,0,8,5,'a','l','i','a','s',0xc0,0x14, 5,'a','l','i','a','s',0xc0,0x14,0,1,0,1,0,0,0,60,0,4,192,0,2,9};
 if(dns_mode==2){rr[12]=0xc0;rr[13]=(unsigned char)u.size;rr[10]=0;rr[11]=2;}
 memcpy(d+u.size,rr,sizeof rr);response(dns,offer,mac,53,53000,d,u.size+sizeof rr);}
 return 1;}return 1;}

static void poll(void){ticks+=100;if(qlen){unsigned n=qlen;qlen=0;net_control_input(queued,n);}}
static uint64_t clockfn(void){return ticks;}
static void listener(const unsigned char from[4],uint16_t port,const void*p,size_t n){assert(!memcmp(from,server,4)&&port==1234&&n==3&&!memcmp(p,"abc",3));delivered++;}
int main(void){net_config_init(mac,tx,poll,clockfn,1000);assert(net_dhcp()&&net_dhcp_ready()&&net_lease_seconds()==3600&&disc==1&&req==1);assert(!memcmp(net_ip,offer,4)&&!memcmp(net_gateway,server,4)&&!memcmp(net_dns,dns,4));unsigned char out[4];assert(net_resolve("example.test",out)&&!memcmp(out,"\xc0\0\x02\x07",4)&&arp==1&&queries==1);dns_mode=1;assert(net_resolve("example.test",out)&&!memcmp(out,"\xc0\0\x02\x09",4));dns_mode=2;assert(!net_resolve("example.test",out));assert(!net_resolve("bad..name",out));assert(net_udp_bind(7777,listener));assert(!net_udp_bind(68,listener));response(server,offer,mac,1234,7777,"abc",3);poll();assert(delivered==1);response(server,offer,mac,1234,7777,"abc",3);queued[44]^=1;poll();assert(delivered==1);puts("PASS DHCP discover/offer/request/ack, lease, ARP next-hop, DNS A/CNAME and loop rejection, UDP listener and bad checksum");return 0;}
