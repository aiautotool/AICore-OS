/* UEFI x64 Microsoft ABI; freestanding. Only read removable media. */
#include <stdint.h>
#include <stddef.h>
#include "../../kernel/memory/uefi_boot.h"
#include "../../kernel/memory/uefi_catalog.h"
typedef uint64_t Status; typedef void* Handle; typedef uint16_t Char16;
#define ERR(n) (0x8000000000000000ULL|(n))
#define PAGE 4096ULL
#define HUGE (2ULL<<20)
#define TABLE_PAGES 130u
typedef struct {uint32_t a;uint16_t b,c;uint8_t d[8];} Guid;
typedef struct {uint64_t signature;uint32_t revision,size,crc,reserved;} Header;
typedef struct Text Text;struct Text {void*reset;Status(*output)(Text*,const Char16*);};
typedef struct {Header h;void*raise_tpl,*restore_tpl;Status(*alloc_pages)(uint32_t,uint32_t,size_t,uint64_t*);Status(*free_pages)(uint64_t,size_t);Status(*get_map)(size_t*,void*,size_t*,size_t*,uint32_t*);Status(*alloc_pool)(uint32_t,size_t,void**);Status(*free_pool)(void*);void *events[6],*protocols[3];Status(*handle_protocol)(Handle,const Guid*,void**);void *next[9];Status(*exit_boot)(Handle,size_t);void *after_exit[10];Status(*locate_protocol)(const Guid*,void*,void**);} Boot;
typedef struct {Header h;Char16*vendor;uint32_t revision;Handle in_handle;void*in;Handle out_handle;Text*out;Handle err_handle;Text*err;void*runtime;Boot*boot;size_t entries;void*config;} System;
typedef struct {uint32_t revision;Handle parent;System*system;Handle device;void*path,*reserved;uint32_t options_size;void*options,*base;uint64_t image_size;uint32_t code_type,data_type;void*unload;} Loaded;
typedef struct File File;struct File {uint64_t rev;Status(*open)(File*,File**,const Char16*,uint64_t,uint64_t);Status(*close)(File*);void*delete;Status(*read)(File*,size_t*,void*);void*write;Status(*get_position)(File*,uint64_t*);Status(*set_position)(File*,uint64_t);};
typedef struct Fs Fs;struct Fs {uint64_t rev;Status(*open_volume)(Fs*,File**);};
typedef struct {Guid guid;void *table;} Config;
static const Guid acpi2_guid={0x8868e871,0xe4f1,0x11d3,{0xbc,0x22,0,0x80,0xc7,0x3c,0x88,0x81}},acpi_guid={0xeb9d2d30,0x2d88,0x11d3,{0x9a,0x16,0,0x90,0x27,0x3f,0xc1,0x4d}};
static int guid_eq(const Guid*a,const Guid*b){const unsigned char*x=(const void*)a,*y=(const void*)b;for(unsigned i=0;i<16;i++)if(x[i]!=y[i])return 0;return 1;}
typedef struct {uint32_t version,width,height,format,masks[4],stride;} GopInfo;
typedef struct {uint32_t max,mode;GopInfo*info;size_t info_bytes;uint64_t fb;size_t fb_bytes;} GopMode;
typedef struct {void*query,*set,*blt;GopMode*mode;} Gop;
static const Guid loaded_guid={0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0,0xa0,0xc9,0x69,0x72,0x3b}},fs_guid={0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0,0xa0,0xc9,0x69,0x72,0x3b}},gop_guid={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
_Static_assert(offsetof(Boot,handle_protocol)==152,"UEFI HandleProtocol ABI");
_Static_assert(offsetof(Boot,exit_boot)==232,"UEFI ExitBootServices ABI");
_Static_assert(offsetof(Boot,locate_protocol)==320,"UEFI LocateProtocol ABI");
static const Char16 banner[]=L"AICore UEFI USB preview\r\n";
static const Char16 * volatile relocated_banner=banner;
static void zero(void*p,size_t n){volatile unsigned char*d=p;while(n--)*d++=0;}
static void copy(void*p,const void*s,size_t n){unsigned char*d=p;const unsigned char*b=s;while(n--)*d++=*b++;}
/* Bounded COM1 diagnostic mirror for headless OVMF; no dependency on GOP. */
static void serial_byte(uint8_t c){
 for(unsigned i=0;i<10000;i++){uint8_t status;__asm__ volatile("inb %1,%0":"=a"(status):"Nd"((uint16_t)0x3fd));if(status==0xff)return;if(status&0x20){__asm__ volatile("outb %0,%1"::"a"(c),"Nd"((uint16_t)0x3f8));return;}}
}
static void print(System*s,const Char16*t){for(const Char16*p=t;*p;p++)serial_byte(*p<128?(uint8_t)*p:'?');if(s->out)s->out->output(s->out,t);}
static void print_status(System*s,const Char16*stage,Status st){
 Char16 hex[19];hex[0]='0';hex[1]='x';
 for(unsigned i=0;i<16;i++){unsigned v=(unsigned)(st>>(60-4*i))&15;hex[2+i]=(Char16)(v<10?'0'+v:'A'+v-10);}
 hex[18]=0;print(s,stage);print(s,hex);print(s,L"\r\n");
}
static Status allocate(Boot*b,uint64_t*addr,size_t pages,unsigned type){return b->alloc_pages(type,2,pages,addr);}
static Status read_file(File*root,const Char16*name,File**f,uint64_t*n){Status st=root->open(root,f,name,1,0);if(st)return st;if((st=(*f)->set_position(*f,UINT64_MAX))||(st=(*f)->get_position(*f,n))||(st=(*f)->set_position(*f,0))){(*f)->close(*f);return st;}return 0;}
static Status read_all(File*f,void*dst,uint64_t n){unsigned char*p=dst;while(n){size_t k=n>(1u<<20)?1u<<20:(size_t)n,got=k;Status s=f->read(f,&got,p);if(s||got!=k)return s?s:ERR(7);p+=k;n-=k;}return 0;}
/* Snapshot only the boot volume root while firmware services are available.
 * Bounds prevent oversized/cyclic firmware directory streams from stalling boot. */
static void snapshot_root(File *root,UefiBoot *h){
 h->catalog_version=UEFI_CATALOG_VERSION;h->catalog_state=UEFI_CATALOG_PARTIAL;
 if(root->set_position(root,0))return;
 uint64_t aligned[128];unsigned partial=0;
 for(unsigned i=0;i<128;i++){
  size_t n=sizeof aligned;Status s=root->read(root,&n,aligned);
  if(s||n>sizeof aligned)return;
  if(!n){h->catalog_state=partial?UEFI_CATALOG_PARTIAL:UEFI_CATALOG_COMPLETE;return;}
  UefiCatalogEntry e;int ok=catalog_decode((const unsigned char *)aligned,n,&e);
  if(ok==2)continue;
  if(ok!=1){partial=1;continue;}
  if(h->catalog_count==UEFI_CATALOG_CAP)return;
  copy(&h->catalog[h->catalog_count++],&e,sizeof e);
 }
}
typedef struct {unsigned char ident[16];uint16_t type,machine;uint32_t version;uint64_t entry,phoff,shoff;uint32_t flags;uint16_t ehsize,phentsize,phnum,shentsize,shnum,shstr;} Elf;
typedef struct {uint32_t type,flags;uint64_t off,va,pa,filesz,memsz,align;} Ph;
static Status load_kernel(Boot*b,File*root,uint64_t*entry,size_t*owned){File*f;uint64_t n;Status st=read_file(root,L"\\KERNEL.ELF",&f,&n);if(st)return st;void*data=0;uint64_t base=UEFI_KERNEL_BASE;size_t pages=0;if(n<sizeof(Elf)||n>4*1024*1024){st=ERR(2);goto done;}st=b->alloc_pool(2,n,&data);if(st)goto done;if((st=read_all(f,data,n)))goto done;Elf*e=data;if(e->ident[0]!=0x7f||e->ident[1]!='E'||e->ident[2]!='L'||e->ident[3]!='F'||e->ident[4]!=2||e->ident[5]!=1||e->type!=2||e->machine!=62||e->version!=1||e->ehsize!=sizeof(Elf)||e->phentsize!=sizeof(Ph)||!e->phnum||e->phnum>32||e->phoff>n||e->phnum>(n-e->phoff)/sizeof(Ph)){st=ERR(2);goto done;}Ph*p=(void*)((unsigned char*)data+e->phoff);uint64_t end=base;int executable=0;for(unsigned i=0;i<e->phnum;i++)if(p[i].type==1){Ph q=p[i];if(q.va!=q.pa||q.pa<base||q.pa>=UEFI_KERNEL_END||q.memsz>UEFI_KERNEL_END-q.pa||q.filesz>q.memsz||q.off>n||q.filesz>n-q.off){st=ERR(2);goto done;}if(q.pa+q.memsz>end)end=q.pa+q.memsz;if((q.flags&1)&&e->entry>=q.pa&&e->entry-q.pa<q.filesz)executable=1;}if(!executable||end<=base){st=ERR(2);goto done;}pages=(end-base+PAGE-1)/PAGE;st=allocate(b,&base,pages,2);if(st){pages=0;goto done;}zero((void*)base,pages*PAGE);for(unsigned i=0;i<e->phnum;i++)if(p[i].type==1)copy((void*)p[i].pa,(unsigned char*)data+p[i].off,p[i].filesz);*entry=e->entry;*owned=pages;
done:if(data)b->free_pool(data);f->close(f);return st;}
static Status load_model(Boot*b,File*root,UefiBoot*h){File*f;uint64_t n;Status s=read_file(root,L"\\MODEL.GUF",&f,&n);if(s==ERR(14))return 0;if(s)return s;if(n<32||n>0xffffffffULL){f->close(f);return ERR(2);}uint64_t a=UEFI_LIMIT-1;size_t pages=(n+PAGE-1)/PAGE;s=allocate(b,&a,pages,1);if(!s){s=read_all(f,(void*)a,n);if(!s&&*(uint32_t*)a!=0x46554747u)s=ERR(2);if(s)b->free_pages(a,pages);else{h->model=a;h->model_bytes=n;}}f->close(f);return s;}
static void map_range(uint64_t*t,uint64_t a,uint64_t n,uint64_t flags){if(!n||a>=UEFI_LIMIT)return;if(n>UEFI_LIMIT-a)n=UEFI_LIMIT-a;uint64_t end=a+n;a&=~(HUGE-1);for(;a<end;a+=HUGE){unsigned g=a>>30,k=(a>>21)&511;t[512*(2+g)+k]=a|flags|0x83;t[512+g]=(uint64_t)(t+512*(2+g))|3;}}
static void tables(UefiBoot*h){uint64_t*t=(void*)h->cr3;zero(t,TABLE_PAGES*PAGE);t[0]=h->pdpt|3;for(uint64_t i=0;i<h->map_bytes;i+=h->desc_bytes){const unsigned char*d=(void*)(h->map+i);uint32_t type=*(const uint32_t*)d;uint64_t a=*(const uint64_t*)(d+8),pages=*(const uint64_t*)(d+24);if((type>=1&&type<=4)||type==7||type==9||type==10){if(pages<=UINT64_MAX/PAGE)map_range(t,a,pages*PAGE,0);}}if(h->fb)map_range(t,h->fb,h->fb_bytes,0x18);if(h->ap_trampoline)map_range(t,0xfee00000ULL,PAGE,0x18);}
Status efi_main(Handle image,System*s){if(!s||!s->boot)return ERR(2);Boot*b=s->boot;print(s,relocated_banner);uint64_t cr4;__asm__ volatile("mov %%cr4,%0":"=r"(cr4));if(cr4&((1ULL<<12)|(1ULL<<17))){print(s,L"Unsupported LA57/PCID firmware mode\r\n");return ERR(3);}Loaded*l=0;Fs*fs=0;File*root=0;Status st=b->handle_protocol(image,&loaded_guid,(void**)&l);if(st||!l){st=st?st:ERR(2);print_status(s,L"LoadedImage: ",st);return st;}if(!l->device){print_status(s,L"Missing boot device: ",ERR(14));return ERR(14);}st=b->handle_protocol(l->device,&fs_guid,(void**)&fs);if(st||!fs){st=st?st:ERR(2);print_status(s,L"SimpleFileSystem: ",st);return st;}st=fs->open_volume(fs,&root);if(st||!root){st=st?st:ERR(2);print_status(s,L"OpenVolume: ",st);return st;}uint64_t hp=0xffffffff;UefiBoot*h=0;size_t owned=0;st=allocate(b,&hp,1,1);if(st)goto fail;h=(void*)hp;zero(h,PAGE);h->magic=UEFI_MAGIC;
 /* Optional AP bootstrap: own the SIPI page and stacks before ExitBootServices.
    If low memory is unavailable, retain the single-core fallback. */
 uint64_t ap=0x8000;if(!allocate(b,&ap,1,2)){
  uint64_t stacks=0xffbfffffULL;
  if(!allocate(b,&stacks,512,1)){h->ap_trampoline=ap;h->ap_stacks=stacks;}
  else b->free_pages(ap,1);
 }
 uint64_t entry=0;print(s,L"Loading kernel ELF\r\n");if((st=load_kernel(b,root,&entry,&owned))){print_status(s,L"Kernel ELF open/read/allocation: ",st);goto fail;}print(s,L"Loading optional model\r\n");if((st=load_model(b,root,h))){print_status(s,L"Optional model unavailable; booting offline: ",st);st=0;}if(!h->model)print(s,L"No model: continuing to kernel\r\n");File*net=0;if(!root->open(root,&net,L"\\NET.ON",1,0)){h->network=1;net->close(net);}snapshot_root(root,h);root->close(root);root=0;
 if(s->config&&s->entries<=4096){Config*c=s->config;for(size_t j=0;j<s->entries;j++){if(guid_eq(&c[j].guid,&acpi2_guid)){h->rsdp=(uint64_t)c[j].table;break;}if(guid_eq(&c[j].guid,&acpi_guid))h->rsdp=(uint64_t)c[j].table;}}
 Gop*g=0;if(!b->locate_protocol(&gop_guid,0,(void**)&g)&&g&&g->mode&&g->mode->info){GopMode*m=g->mode;GopInfo*i=m->info;if(i->format<=1&&i->width>=320&&i->height>=200&&i->stride>=i->width&&i->stride<=16384&&i->height<=16384&&(uint64_t)i->stride*i->height*4<=m->fb_bytes&&m->fb&&m->fb<UEFI_LIMIT&&m->fb_bytes<=UEFI_LIMIT-m->fb){h->fb=m->fb;h->fb_bytes=m->fb_bytes;h->width=i->width;h->height=i->height;h->stride=i->stride;h->pixel_format=i->format;}}
 uint64_t t=0xffffffff;if((st=allocate(b,&t,TABLE_PAGES,1)))goto fail;h->cr3=t;h->pdpt=t+PAGE;uint64_t mp=0xffffffff;if((st=allocate(b,&mp,64,1)))goto fail;h->map=mp;print(s,L"Kernel and optional GGUF loaded. Leaving firmware.\r\n");for(unsigned retry=0;retry<4;retry++){size_t n=64*PAGE,key=0,desc=0;uint32_t ver=0;st=b->get_map(&n,(void*)mp,&key,&desc,&ver);if(st||desc<40||!n||n>64*PAGE||n%desc||ver!=1){if(retry)for(;;)__asm__ volatile("cli; hlt");goto fail;}h->map_bytes=n;h->desc_bytes=desc;tables(h);st=b->exit_boot(image,key);if(!st){__asm__ volatile("cli":::"memory");typedef void(__attribute__((sysv_abi))*Entry)(UefiBoot*);((Entry)entry)(h);for(;;)__asm__ volatile("hlt");}if(st!=ERR(2))break;} /* after first ExitBootServices call, no console/protocol operations */
 for(;;)__asm__ volatile("cli; hlt");
fail:if(root)root->close(root);if(h){if(h->map)b->free_pages(h->map,64);if(h->cr3)b->free_pages(h->cr3,TABLE_PAGES);if(h->model)b->free_pages(h->model,(h->model_bytes+PAGE-1)/PAGE);if(h->ap_trampoline)b->free_pages(h->ap_trampoline,1);if(h->ap_stacks)b->free_pages(h->ap_stacks,512);b->free_pages(hp,1);}if(owned)b->free_pages(UEFI_KERNEL_BASE,owned);print_status(s,L"AICore UEFI load failed: ",st);return st?st:ERR(2);}
