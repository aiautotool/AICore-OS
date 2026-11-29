#include "tcp.h"
#include "ethernet.h"
#include "rest.h"
#define MSS 1200u
#define RXCAP 4096u
#define SYN 2u
#define ACK 16u
#define FIN 1u
#define RST 4u
#define PSH 8u
static unsigned char mac[6],ip[4],peer[6],remote[4],in[RXCAP],out[MSS],frame[14+40+MSS];
static unsigned port,state,rxn,txn,serving,closed,connections,retries,peer_fin,peer_mss,peer_window;
static uint32_t snd,una,rcv,serial;
static uint64_t activity;
static int (*send_frame)(const unsigned char*,unsigned);
static void (*pump)(void);
static uint64_t (*now)(void),freq;
static void copy(unsigned char*d,const unsigned char*s,unsigned n){while(n--)*d++=*s++;}
static int equal(const unsigned char*a,const unsigned char*b,unsigned n){while(n--)if(*a++!=*b++)return 0;return 1;}
static unsigned rd16(const unsigned char*p){return (unsigned)p[0]<<8|p[1];}
static uint32_t rd32(const unsigned char*p){return (uint32_t)rd16(p)<<16|rd16(p+2);}
static void w16(unsigned char*p,unsigned n){p[0]=n>>8;p[1]=n;}
static void w32(unsigned char*p,uint32_t n){w16(p,n>>16);w16(p+2,n);}
static int before(uint32_t a,uint32_t b){return (int32_t)(a-b)<0;}
static void reset(void){state=rxn=txn=peer_fin=0;closed=1;}
static int segment(uint32_t seq,unsigned flags,const unsigned char*data,unsigned n){unsigned char*h=frame+14,*t=h+20;for(unsigned i=0;i<40;i++)h[i]=0;copy(frame,peer,6);copy(frame+6,mac,6);w16(frame+12,0x800);h[0]=0x45;w16(h+2,40+n);h[8]=64;h[9]=6;copy(h+12,ip,4);copy(h+16,remote,4);w16(h+10,net_checksum(h,20));w16(t,8080);w16(t+2,port);w32(t+4,seq);w32(t+8,rcv);t[12]=0x50;t[13]=flags;w16(t+14,serving?0:RXCAP-rxn);if(n)copy(t+20,data,n);w16(t+16,net_l4_checksum(ip,remote,6,t,20+n));return send_frame(frame,54+n);}
void tcp_init(const unsigned char m[6],const unsigned char a[4],int(*s)(const unsigned char*,unsigned),void(*p)(void),uint64_t(*c)(void),uint64_t hz){copy(mac,m,6);copy(ip,a,4);send_frame=s;pump=p;now=c;freq=hz?hz:1;reset();serving=0;}
void tcp_input(const unsigned char*f,size_t n){if(!send_frame||n<54||!equal(f,mac,6)||rd16(f+12)!=0x800)return;const unsigned char*h=f+14,*t=h+20;unsigned total=rd16(h+2);if(h[0]!=0x45||h[9]!=6||total<40||total>n-14||(rd16(h+6)&0xbfff)||!equal(h+16,ip,4)||net_checksum(h,20))return;unsigned th=(t[12]>>4)*4,flags=t[13],p=rd16(t),bytes=total-20;if(th<20||th>bytes||rd16(t+2)!=8080||net_l4_checksum(h+12,h+16,6,t,bytes))return;bytes-=th;uint32_t seq=rd32(t+4),ack=rd32(t+8);
 if(state && !serving && now()-activity>freq*30)reset();
 if(state==3&&(flags&SYN)&&!(flags&ACK))reset();
 if(!state){if(serving||!(flags&SYN)||(flags&(ACK|RST|FIN)))return;copy(peer,f+6,6);copy(remote,h+12,4);port=p;peer_window=rd16(t+14);peer_mss=536;for(unsigned i=20;i<th;){unsigned k=t[i++];if(!k)break;if(k==1)continue;if(i>=th)break;unsigned l=t[i++];if(l<2||l-2>th-i)break;if(k==2&&l==4){unsigned m=rd16(t+i);if(m)peer_mss=m>MSS?MSS:m;}i+=l-2;}rcv=seq+1;una=(uint32_t)now()+(++serial)*65537u;snd=una+1;state=1;closed=0;activity=now();segment(una,SYN|ACK,0,0);return;}
 if(p!=port||!equal(h+12,remote,4)||!equal(f+6,peer,6))return;
 if(flags&RST){if(seq==rcv)reset();return;}activity=now();
 if(state==1){if((flags&SYN)&&seq+1==rcv){segment(una,SYN|ACK,0,0);return;}if(!(flags&ACK)||ack!=snd||seq!=rcv)return;una=ack;state=2;connections++;}
 if((flags&ACK)&&!before(ack,una)&&!before(snd,ack)){una=ack;peer_window=rd16(t+14);}
 if(state==3){if((flags&FIN)&&seq==rcv&&!bytes){rcv++;segment(snd,ACK,0,0);reset();}return;}
 if(bytes||(flags&FIN)){if(seq==rcv&&!serving&&bytes<=RXCAP-rxn){copy(in+rxn,t+th,bytes);rxn+=bytes;rcv+=bytes;if(flags&FIN){rcv++;peer_fin=1;}}else if(seq==rcv&&!bytes&&(flags&FIN)){rcv++;peer_fin=1;}segment(snd,ACK,0,0);}
}
/* Stop-and-wait: retain unacknowledged segment, bounded retries. RX never dispatches HTTP. */
static int reliable(unsigned flags,const unsigned char*p,unsigned n){if(closed)return 0;uint32_t start=snd;snd+=n+!!(flags&FIN);for(unsigned attempt=0;attempt<5;attempt++){if(attempt)retries++;segment(start,flags|ACK,p,n);uint64_t begin=now();for(unsigned spins=0;spins<2000000;spins++){pump();if(closed)return 0;if(una==snd)return 1;if(now()-begin>=freq/2)break;}}reset();return 0;}
void tcp_flush(void){unsigned n=txn,off=0;txn=0;while(off<n&&!closed){/* Bounded wait for window update, no persist probe in preview. */uint64_t begin=now();for(unsigned spins=0;!peer_window&&!closed&&spins<2000000&&now()-begin<freq*2;spins++)pump();if(!peer_window){reset();return;}unsigned take=n-off;if(take>peer_mss)take=peer_mss;if(take>peer_window)take=peer_window;if(!reliable(PSH,out+off,take))return;off+=take;}}
void tcp_write(unsigned char c){if(closed)return;out[txn++]=c;if(txn==MSS)tcp_flush();}
/* Wait until headers and exact Content-Length body are available; HTTP parser validates syntax. */
static int complete(void){unsigned h=0;for(unsigned i=3;i<rxn;i++)if(in[i-3]=='\r'&&in[i-2]=='\n'&&in[i-1]=='\r'&&in[i]=='\n'){h=i+1;break;}if(!h)return rxn==RXCAP||peer_fin;unsigned cl=0;for(unsigned i=0;i+15<h;i++){if(i&&in[i-1]!='\n')continue;static const char k[]="content-length:";unsigned j=0;for(;j<15;j++){unsigned c=in[i+j];if(c>='A'&&c<='Z')c+=32;if(c!=(unsigned char)k[j])break;}if(j!=15)continue;unsigned x=i+15;while(x<h&&(in[x]==' '||in[x]=='\t'))x++;while(x<h&&in[x]>='0'&&in[x]<='9'){if(cl>RXCAP)return 1;cl=cl*10+in[x++]-'0';}break;}return cl>RXCAP-h||rxn>=h+cl||peer_fin;}
void tcp_service(void){if(!send_frame||serving)return;if(state&&now()-activity>freq*30){reset();return;}if(state!=2||!rxn||!complete())return;serving=1;/* Close receive window; one HTTP request per connection. */rest_network_request(in,rxn,tcp_write,tcp_flush);tcp_flush();if(!closed&&reliable(FIN,0,0)&&!peer_fin){state=3;activity=now();}else reset();serving=0;}
unsigned tcp_connections(void){return connections;}unsigned tcp_retries(void){return retries;}
