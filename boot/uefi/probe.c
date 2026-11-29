/* Native x86-64 UEFI PE/COFF entry: firmware map probe, not kernel handoff.
   UEFI x64 ABI is Microsoft x64; compiled targeting COFF. */
#include <stdint.h>
#include <stddef.h>
typedef uint64_t Status;typedef void* Handle;typedef uint16_t Char16;
typedef struct {uint64_t signature;uint32_t revision,size,crc,reserved;} Header;
typedef struct Text Text;struct Text {void*reset;Status(*output)(Text*,const Char16*);};
typedef struct {Header h;void*raise_tpl,*restore_tpl,*alloc_pages,*free_pages;Status(*get_map)(size_t*,void*,size_t*,size_t*,uint32_t*);Status(*alloc_pool)(uint32_t,size_t,void**);Status(*free_pool)(void*);} Boot;
typedef struct {Header h;Char16*vendor;uint32_t revision;Handle in_handle;void*in;Handle out_handle;Text*out;Handle err_handle;Text*err;void*runtime;Boot*boot;size_t entries;void*config;} System;
static void print(System*s,const Char16*t){if(s->out)s->out->output(s->out,t);}
static void number(System*s,uint64_t n){Char16 b[24];unsigned i=23;b[i]=0;do{b[--i]=(Char16)('0'+n%10);n/=10;}while(n);print(s,b+i);}
static const Char16 banner_text[]=L"AICore UEFI firmware probe\r\n";
static const Char16 * volatile banner=banner_text;
Status efi_main(Handle image,System*s){(void)image;if(!s||!s->boot||!s->out)return 0x8000000000000002ULL;print(s,banner);Boot*b=s->boot;size_t size=0,key=0,desc=0;uint32_t version=0;Status st=b->get_map(&size,0,&key,&desc,&version);if(st!=0x8000000000000005ULL||!desc||desc<40||size>16*1024*1024)return st?st:0x8000000000000002ULL;void*map=0;size+=desc*16;st=b->alloc_pool(2,size,&map);if(st)return st;st=b->get_map(&size,map,&key,&desc,&version);if(!st&&desc>=40&&size%desc==0){uint64_t pages=0;for(size_t i=0;i<size;i+=desc){unsigned char*p=(unsigned char*)map+i;if(*(uint32_t*)p==7)pages+=*(uint64_t*)(p+24);}print(s,L"Conventional RAM MiB: ");number(s,pages/256);print(s,L"\r\nMemory descriptors: ");number(s,size/desc);print(s,L"\r\nFirmware probe PASS (kernel handoff not implemented)\r\n");}else if(!st)st=0x8000000000000002ULL;b->free_pool(map);return st;}
