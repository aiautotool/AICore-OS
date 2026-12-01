#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <ucontext.h>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>
/* Executes the disk's unmodified 64-bit kernel at its linked address. Only
   port I/O and privileged CPU instructions are simulated; not a VM boot. */
static char cmds[128]="qload 8\r";static unsigned cmdlen=8;
static int listener=-1,client=-1,api_dlab=0,api_pending=-1;
static void poll_api(void){if(client<0)client=accept4(listener,0,0,SOCK_NONBLOCK);if(client<0||api_pending>=0)return;unsigned char c;ssize_t n=recv(client,&c,1,MSG_DONTWAIT);if(n==1)api_pending=c;else if(n==0||(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK)){close(client);client=-1;}}
static void api_send(unsigned char a){if(client>=0&&send(client,&a,1,MSG_NOSIGNAL)!=1){close(client);client=-1;api_pending=-1;}}
static volatile sig_atomic_t pos, dlab;
static void trap(int sig,siginfo_t *info,void *ctx){
 (void)sig;(void)info;ucontext_t *u=ctx;greg_t *r=u->uc_mcontext.gregs;
 unsigned char *p=(void*)r[REG_RIP];unsigned port=(unsigned)r[REG_RDX]&65535;unsigned char a=r[REG_RAX];int len=1;
 if(*p==0xec || *p==0xe4){if(*p==0xe4){port=p[1];len=2;} unsigned v=0;if(port==0x3fd)v=0x20|(pos<(int)cmdlen);else if(port==0x3f8&&pos<(int)cmdlen)v=cmds[pos++];else if(port==0x2fd){poll_api();v=32|(api_pending>=0);}else if(port==0x2f8&&api_pending>=0){v=api_pending;api_pending=-1;}r[REG_RAX]=(r[REG_RAX]&~255LL)|v;}
 else if(*p==0xee || *p==0xe6){if(*p==0xe6){port=p[1];len=2;} if(port==0x2fb)api_dlab=!!(a&128);if(port==0x2f8&&!api_dlab)api_send(a);if(port==0x3fb)dlab=!!(a&128);if(port==0x3f8&&!dlab)if(write(1,&a,1)!=1)_exit(4);}
 else if(p[0]==0x0f&&p[1]==0x20&&p[2]==0xe0){r[REG_RAX]=0x620;len=3;}
 else if(p[0]==0x0f&&p[1]==0x22&&p[2]==0xe0)len=3;
 else if(p[0]==0x0f&&p[1]==0x01&&p[2]==0xd1)len=3;
 else if(p[0]==0xfa){}
 else if(p[0]==0xf4){if(pos==(int)cmdlen)_exit(0);_exit(5);}
 else {const char msg[]="\nUnexpected kernel fault\n";write(2,msg,sizeof msg-1);_exit(6);}
 r[REG_RIP]+=len;
}
static void map(uintptr_t base,size_t n){if(mmap((void*)base,n,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==MAP_FAILED){perror("mmap");exit(1);}}
static void read_into(const char *file,void*dst,size_t n,off_t off){int f=open(file,O_RDONLY);if(f<0||pread(f,dst,n,off)!=(ssize_t)n){perror(file);exit(2);}close(f);}
struct __attribute__((packed)) e820 {uint64_t base,len;uint32_t type,attr;};
int main(int argc,char **argv){if(argc!=3)return 2;const char *payload=getenv("AICORE_TEST_PAYLOAD");if(!payload)payload="build/fixture.ram";const char *command=getenv("AICORE_TEST_COMMAND");if(command){if(strlen(command)>=sizeof cmds)return 2;strcpy(cmds,command);}cmdlen=strlen(cmds);map(0x4000,0x2000);map(0x10000,0x80000);map(0x1000000,0x3000000);/* Match the 384-sector BIOS image budget; the old 256-sector copy truncated rodata. */read_into("build/aicore.img",(void*)0x10000,384*512,512);struct stat s;if(stat(payload,&s))return 2;read_into(payload,(void*)0x1000000,s.st_size,0);*(volatile uint16_t*)0x4ff0=1;*(struct e820*)0x5000=(struct e820){0x100000,0x3f00000,1,1};struct sigaction sa={.sa_sigaction=trap,.sa_flags=SA_SIGINFO};sigemptyset(&sa.sa_mask);sigaction(SIGSEGV,&sa,0);sigaction(SIGILL,&sa,0);listener=socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK,0);struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};if(listener<0||bind(listener,(void*)&addr,sizeof addr)||listen(listener,8))return 7;socklen_t alen=sizeof addr;if(getsockname(listener,(void*)&addr,&alen))return 7;printf("TCP_TEST_PORT=%u\n",ntohs(addr.sin_port));fflush(stdout);alarm(60);unsigned long entry=strtoul(argv[1],0,16);unsigned long bss=strtoul(argv[2],0,16);memset((void*)bss,0,0x80000-bss);((void(*)(void))entry)();return 3;}
