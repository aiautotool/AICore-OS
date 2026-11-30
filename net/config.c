#include "config.h"
#include "ethernet.h"
#include "udp.h"
unsigned char net_ip[4]={10,0,2,15},net_mask[4]={255,255,255,0},net_gateway[4]={10,0,2,2},net_dns[4]={10,0,2,3};
static unsigned char local[6],next_ip[4],next_mac[6],offer[4],server[4],mask[4],gateway[4],dns[4],answer[4];
static unsigned arp_ok,dhcp_state,dns_pending,dns_ok;static uint32_t xid,lease,offered_lease;static uint16_t dns_id,listener;static NetUdpRecv recv_cb;
static uint64_t (*clock_fn)(void),hz;static int(*send_fn)(const unsigned char*,unsigned);static void(*poll_fn)(void);
static void cp(unsigned char*d,const unsigned char*s,unsigned n){while(n--)*d++=*s++;}
static void z(unsigned char*p,unsigned n){while(n--)*p++=0;}
static int eq(const unsigned char*a,const unsigned char*b,unsigned n){while(n--)if(*a++!=*b++)return 0;return 1;}
static unsigned r16(const unsigned char*p){return (unsigned)p[0]<<8|p[1];}
static uint32_t r32(const unsigned char*p){return ((uint32_t)r16(p)<<16)|r16(p+2);}
static void w16(unsigned char*p,unsigned v){p[0]=v>>8;p[1]=v;}
static void w32(unsigned char*p,uint32_t v){w16(p,v>>16);w16(p+2,v);}
static const unsigned char broadcast[6]={255,255,255,255,255,255},zeroip[4]={0};
void net_config_init(const unsigned char mac[6],int(*s)(const unsigned char*,unsigned),void(*p)(void),uint64_t(*c)(void),uint64_t rate){cp(local,mac,6);send_fn=s;poll_fn=p;clock_fn=c;hz=rate?rate:1;dhcp_state=arp_ok=dns_pending=dns_ok=0;listener=0;recv_cb=0;lease=0;}
static int datagram(const unsigned char from[4],const unsigned char to[4],const unsigned char mac[6],uint16_t sport,uint16_t dport,const void*p,size_t n){unsigned char f[1514];if(!send_fn||n>1472)return 0;unsigned char*h=f+14;cp(f,mac,6);cp(f+6,local,6);w16(f+12,0x800);z(h,20);h[0]=0x45;w16(h+2,n+28);h[8]=64;h[9]=17;cp(h+12,from,4);cp(h+16,to,4);w16(h+10,net_checksum(h,20));return udp_encode(h+20,1480,from,to,sport,dport,p,n)&&send_fn(f,42+n);}
static int wait_flag(const unsigned *flag,unsigned wanted,uint64_t duration){uint64_t start=clock_fn();for(unsigned i=0;i<4000000;i++){if(*flag==wanted)return 1;poll_fn();if(clock_fn()-start>=duration)break;}return *flag==wanted;}
static int arp(const unsigned char target[4]){if(arp_ok&&eq(next_ip,target,4))return 1;cp(next_ip,target,4);arp_ok=0;unsigned char f[42];cp(f,broadcast,6);cp(f+6,local,6);w16(f+12,0x806);unsigned char*p=f+14;w16(p,1);w16(p+2,0x800);p[4]=6;p[5]=4;w16(p+6,1);cp(p+8,local,6);cp(p+14,net_ip,4);z(p+18,6);cp(p+24,target,4);for(unsigned i=0;i<3;i++){send_fn(f,42);if(wait_flag(&arp_ok,1,hz/3))return 1;}return 0;}
int net_udp_bind(uint16_t port,NetUdpRecv cb){if(!port||port==68||port==53000)return 0;listener=cb?port:0;recv_cb=cb;return 1;}
int net_udp_send(const unsigned char to[4],uint16_t sport,uint16_t dport,const void*p,size_t n){if(!send_fn||!to||!sport||!dport||n>1472)return 0;int same=1;for(unsigned i=0;i<4;i++)if((to[i]&net_mask[i])!=(net_ip[i]&net_mask[i]))same=0;const unsigned char*hop=same?to:net_gateway;if(eq(hop,zeroip,4)||!arp(hop))return 0;return datagram(net_ip,to,next_mac,sport,dport,p,n);}
static void dhcp_send(unsigned type){unsigned char p[300];z(p,sizeof p);p[0]=1;p[1]=1;p[2]=6;w32(p+4,xid);w16(p+10,0x8000);cp(p+28,local,6);w32(p+236,0x63825363);unsigned i=240;p[i++]=53;p[i++]=1;p[i++]=type;if(type==3){p[i++]=50;p[i++]=4;cp(p+i,offer,4);i+=4;p[i++]=54;p[i++]=4;cp(p+i,server,4);i+=4;}p[i++]=55;p[i++]=4;p[i++]=1;p[i++]=3;p[i++]=6;p[i++]=51;p[i++]=255;datagram(zeroip,broadcast,broadcast,68,67,p,sizeof p);}
static void dhcp_receive(const unsigned char*p,size_t n){if(n<240||p[0]!=2||p[1]!=1||p[2]!=6||r32(p+4)!=xid||!eq(p+28,local,6)||r32(p+236)!=0x63825363)return;unsigned type=0;unsigned char sid[4]={0},m[4]={255,255,255,0},g[4]={0},d[4]={0};uint32_t l=0;for(size_t i=240;i<n;){unsigned k=p[i++];if(k==255)break;if(!k)continue;if(i>=n)return;unsigned len=p[i++];if(len>n-i)return;if(k==53&&len==1)type=p[i];else if(k==54&&len==4)cp(sid,p+i,4);else if(k==1&&len==4)cp(m,p+i,4);else if(k==3&&len>=4)cp(g,p+i,4);else if(k==6&&len>=4)cp(d,p+i,4);else if(k==51&&len==4)l=r32(p+i);i+=len;}
 if(dhcp_state==1&&type==2&&!eq(p+16,zeroip,4)&&!eq(sid,zeroip,4)){cp(offer,p+16,4);cp(server,sid,4);cp(mask,m,4);cp(gateway,g,4);cp(dns,d,4);offered_lease=l;dhcp_state=2;}
 else if(dhcp_state==3&&type==5&&eq(p+16,offer,4)&&eq(sid,server,4)){cp(net_ip,offer,4);cp(net_mask,m,4);cp(net_gateway,eq(g,zeroip,4)?gateway:g,4);cp(net_dns,eq(d,zeroip,4)?dns:d,4);lease=l?l:offered_lease;dhcp_state=4;arp_ok=0;}
 else if(dhcp_state==3&&type==6&&eq(sid,server,4))dhcp_state=0;
}
int net_dhcp(void){if(!send_fn)return 0;xid=(uint32_t)clock_fn()^0xa1c04342u;dhcp_state=1;for(unsigned i=0;i<2&&dhcp_state==1;i++){dhcp_send(1);wait_flag(&dhcp_state,2,hz/2);}if(dhcp_state!=2){dhcp_state=0;return 0;}dhcp_state=3;for(unsigned i=0;i<2&&dhcp_state==3;i++){dhcp_send(3);wait_flag(&dhcp_state,4,hz/2);}if(dhcp_state==4)return 1;dhcp_state=0;return 0;}
unsigned net_dhcp_ready(void){return dhcp_state==4;}uint32_t net_lease_seconds(void){return lease;}
/* Decode compressed DNS names with bounded traversal and normalized ASCII case. */
static int dns_name(const unsigned char*p,size_t n,size_t*offset,unsigned char out[256]){
 size_t at=*offset,end=0,used=0;unsigned hops=0;
 while(at<n&&hops++<128){unsigned len=p[at++];
  if(!len){if(!end)end=at;if(used>=256)return 0;out[used]=0;*offset=end;return 1;}
  if((len&0xc0)==0xc0){if(at>=n)return 0;unsigned target=((len&63)<<8)|p[at++];if(target>=n)return 0;if(!end)end=at;at=target;continue;}
  if((len&0xc0)||len>63||len>n-at||used+len+1>=256)return 0;
  if(used)out[used++]='.';
  for(unsigned j=0;j<len;j++){unsigned char c=p[at++];if(c>='A'&&c<='Z')c+=32;out[used++]=c;}
 }
 return 0;
}
static int dns_equal(const unsigned char*a,const unsigned char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static unsigned char question[256];static size_t question_len;
static void dns_receive(const unsigned char*p,size_t n){
 if(!dns_pending||n<12||r16(p)!=dns_id||(r16(p+2)&0xfa0f)!=0x8000||(r16(p+2)&0x0200)||r16(p+4)!=1)return;
 size_t q=12;if(question_len>n-q||!eq(p+q,question,question_len))return;
 unsigned char current[256],owner[256],target[256];size_t name_at=12;
 if(!dns_name(p,n,&name_at,current))return;
 size_t begin=12+question_len;unsigned count=r16(p+6);if(count>64)return;
 /* Revisit the answer section for each alias; this handles record reordering. */
 for(unsigned depth=0;depth<8;depth++){
  size_t at=begin;int alias=0;
  for(unsigned j=0;j<count;j++){
   if(!dns_name(p,n,&at,owner)||n-at<10)return;
   unsigned type=r16(p+at),klass=r16(p+at+2),len=r16(p+at+8);at+=10;if(len>n-at)return;
   if(klass==1&&dns_equal(owner,current)){
    if(type==1&&len==4){cp(answer,p+at,4);dns_ok=1;return;}
    if(type==5&&!alias){size_t next=at;if(!dns_name(p,n,&next,target)||next!=at+len)return;alias=1;}
   }
   at+=len;
  }
  if(!alias||dns_equal(current,target))return;
  for(unsigned i=0;i<256;i++){current[i]=target[i];if(!target[i])break;}
 }
}
int net_resolve(const char*name,unsigned char out[4]){if(!name||!out||!send_fn||dns_pending||eq(net_dns,zeroip,4))return 0;unsigned char p[272];z(p,12);dns_id=(uint16_t)(clock_fn()+(uint64_t)dns_id+1);w16(p,dns_id);w16(p+2,0x0100);w16(p+4,1);size_t i=12;const char*s=name;while(*s){if(i>=263)return 0;size_t off=i++;unsigned len=0;while(*s&&*s!='.'){unsigned ch=(unsigned char)*s++;if(!((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-')||++len>63||i>=263)return 0;p[i++]=ch;}if(!len)return 0;p[off]=len;if(*s)s++;}if(i==12)return 0;p[i++]=0;w16(p+i,1);w16(p+i+2,1);i+=4;question_len=i-12;cp(question,p+12,question_len);dns_pending=1;dns_ok=0;for(unsigned k=0;k<2;k++){if(net_udp_send(net_dns,53000,53,p,i)&&wait_flag(&dns_ok,1,hz))break;}dns_pending=0;if(!dns_ok)return 0;cp(out,answer,4);return 1;}
void net_control_input(const unsigned char*f,size_t n){if(!send_fn||n<14)return;unsigned type=r16(f+12);const unsigned char*p=f+14;if(type==0x806&&n>=42&&eq(f,local,6)&&r16(p)==1&&r16(p+2)==0x800&&p[4]==6&&p[5]==4&&r16(p+6)==2&&eq(p+8,f+6,6)&&eq(p+14,next_ip,4)&&eq(p+18,local,6)&&eq(p+24,net_ip,4)){cp(next_mac,p+8,6);arp_ok=1;return;}
 if(type!=0x800||n<42||(!eq(f,local,6)&&!eq(f,broadcast,6))||p[0]!=0x45||p[9]!=17||(r16(p+6)&0xbfff)||net_checksum(p,20))return;
 unsigned l=r16(p+2);if(l<28||l>n-14)return;UdpDatagram u;if(!udp_decode(&u,p+12,p+16,p+20,l-20))return;if(u.src==67&&u.dst==68&&(dhcp_state==1||dhcp_state==3)){dhcp_receive(u.data,u.size);return;}if(!eq(p+16,net_ip,4))return;if(u.src==53&&u.dst==53000&&eq(p+12,net_dns,4)){dns_receive(u.data,u.size);return;}if(recv_cb&&u.dst==listener)recv_cb(p+12,u.src,u.data,u.size);}
