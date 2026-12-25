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
/* Match boot/bios/boot.S: six 64-sector reads (192 KiB). */
/* Executes the disk's unmodified 64-bit kernel at its linked address. Only
   port I/O and privileged CPU instructions are simulated; not a VM boot. */
static const char cmds[]="help\rstatus\rgen ai\rtest\rqtest\rqwtest\rqload 8\rqrun 4 3 7\rqrun 8 3\rqload 0\rhalt\r";
static volatile sig_atomic_t pos, dlab;
static void trap(int sig,siginfo_t *info,void *ctx){
 (void)sig;(void)info;ucontext_t *u=ctx;greg_t *r=u->uc_mcontext.gregs;
 unsigned char *p=(void*)r[REG_RIP];unsigned port=(unsigned)r[REG_RDX]&65535;unsigned char a=r[REG_RAX];int len=1;
 if(*p==0xec || *p==0xe4){if(*p==0xe4){port=p[1];len=2;} unsigned v=0;if(port==0x3fd)v=0x20|(pos<(int)sizeof(cmds)-1);else if(port==0x3f8&&pos<(int)sizeof(cmds)-1)v=cmds[pos++];r[REG_RAX]=(r[REG_RAX]&~255LL)|v;}
 else if(*p==0xee || *p==0xe6){if(*p==0xe6){port=p[1];len=2;} if(port==0x3fb)dlab=!!(a&128);if(port==0x3f8&&!dlab)if(write(1,&a,1)!=1)_exit(4);}
 else if(p[0]==0x0f&&p[1]==0x20&&p[2]==0xe0){r[REG_RAX]=0x620;len=3;}
 else if(p[0]==0x0f&&p[1]==0x22&&p[2]==0xe0)len=3;
 else if(p[0]==0x0f&&p[1]==0x01&&p[2]==0xd1)len=3;
 else if(p[0]==0xfa){}
 else if(p[0]==0xf4){if(pos==(int)sizeof(cmds)-1)_exit(0);_exit(5);}
 else {const char msg[]="\nUnexpected kernel fault\n";write(2,msg,sizeof msg-1);_exit(6);}
 r[REG_RIP]+=len;
}
static void map(uintptr_t base,size_t n){if(mmap((void*)base,n,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==MAP_FAILED){perror("mmap");exit(1);}}
static void read_into(const char *file,void*dst,size_t n,off_t off){int f=open(file,O_RDONLY);if(f<0||pread(f,dst,n,off)!=(ssize_t)n){perror(file);exit(2);}close(f);}
struct __attribute__((packed)) e820 {uint64_t base,len;uint32_t type,attr;};
int main(int argc,char **argv){if(argc!=3)return 2;map(0x4000,0x2000);map(0x10000,0x80000);map(0x1000000,0x3000000);read_into("build/aicore.img",(void*)0x10000,384*512,512);struct stat s;if(stat("build/fixture.ram",&s))return 2;read_into("build/fixture.ram",(void*)0x1000000,s.st_size,0);*(volatile uint16_t*)0x4ff0=1;*(struct e820*)0x5000=(struct e820){0x100000,0x3f00000,1,1};struct sigaction sa={.sa_sigaction=trap,.sa_flags=SA_SIGINFO};sigemptyset(&sa.sa_mask);sigaction(SIGSEGV,&sa,0);sigaction(SIGILL,&sa,0);alarm(15);unsigned long entry=strtoul(argv[1],0,16);unsigned long bss=strtoul(argv[2],0,16);memset((void*)bss,0,0x80000-bss);((void(*)(void))entry)();return 3;}
