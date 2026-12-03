#include "storage.h"
#include "../desktop/files/browser.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned reads,writes,flushes;static int failflush;
static int rd(void*c,uint64_t l,unsigned char*b){reads++;return !fseek(c,(long)(l*512),SEEK_SET)&&fread(b,1,512,c)==512;}
static int wr(void*c,uint64_t l,const unsigned char*b){writes++;return !fseek(c,(long)(l*512),SEEK_SET)&&fwrite(b,1,512,c)==512;}
static int fl(void*c){flushes++;return !fflush(c)&&!failflush;}
static int seen_model(void*ctx,const FatEntry*e){if(!strcmp(e->name,"MODEL.RAM")){assert(e->bytes==1536&&!e->directory);(*(unsigned*)ctx)++;}return 1;}
static void entry(unsigned char *p,const char *name,unsigned attr,unsigned cluster,unsigned bytes){
 memset(p,0,32);memcpy(p,name,11);p[11]=(unsigned char)attr;
 p[20]=(unsigned char)(cluster>>16);p[21]=(unsigned char)(cluster>>24);
 p[26]=(unsigned char)cluster;p[27]=(unsigned char)(cluster>>8);
 for(unsigned i=0;i<4;i++)p[28+i]=(unsigned char)(bytes>>(8*i));
}
static void lfn_fixture(unsigned char *p,const char *alias,const uint16_t *name,unsigned len){
 unsigned sum=0;for(unsigned i=0;i<11;i++)sum=(((sum&1)<<7)+(sum>>1)+(unsigned char)alias[i])&255;
 unsigned slots=(len+13)/13;
 static const unsigned off[]={1,3,5,7,9,14,16,18,20,22,24,28,30};
 for(unsigned ord=slots;ord;ord--,p+=32){
  memset(p,0,32);p[0]=(unsigned char)(ord|(ord==slots?64:0));p[11]=15;p[13]=(unsigned char)sum;
  for(unsigned i=0;i<13;i++){unsigned k=(ord-1)*13+i,c=k<len?name[k]:k==len?0:0xffff;p[off[i]]=c;p[off[i]+1]=c>>8;}
 }
}
static int seen_note(void *ctx,const FatEntry *e){
 if(!strcmp(e->name,"README.TXT"))(*(unsigned*)ctx)++;
 return 1;
}
static void relative_tests(FILE*fp,BlockDevice raw,BlockCache*cache,uint64_t base,uint64_t n){
 BlockDevice d=block_cache(cache,raw);FatVolume v;assert(fat_mount(&v,d,base,n));
 assert(v.geometry.spc==1&&v.root==2);
 unsigned char root[512],fat[512],dir[512]={0},payload[512]={0},work[512];
 uint64_t rl=v.geometry.data,flba=v.geometry.fat;
 assert(rd(fp,rl,root)&&rd(fp,flba,fat));memcpy(work,root,512);
 entry(work+32,"NOTES      ",16,6,0);assert(wr(fp,rl,work));
 memcpy(work,fat,512);
 for(unsigned c=6;c<=7;c++){work[c*4]=work[c*4+1]=work[c*4+2]=255;work[c*4+3]=15;}
 assert(wr(fp,flba,work));
 entry(dir,".          ",16,6,0);entry(dir+32,"..         ",16,0,0);
 entry(dir+64,"README  TXT",32,7,5);entry(dir+96,"EMPTY   TXT",32,0,0);
 memcpy(payload,"hello",5);
 assert(wr(fp,rl+4,dir)&&wr(fp,rl+5,payload)&&fl(fp));
 d=block_cache(cache,raw);assert(fat_mount(&v,d,base,n));
 FatEntry e;unsigned seen=0;char text[8]={0};
 assert(fat_stat_relative(&v,0,"notes",&e)&&e.directory&&e.cluster==6);
 assert(fat_list_relative(&v,0,"notes",seen_note,&seen)&&seen==1);
 assert(fat_stat_relative(&v,6,"readme.txt",&e)&&!e.directory&&e.bytes==5);
 assert(fat_read_relative(&v,0,"notes/readme.txt",0,text,5)&&!strcmp(text,"hello"));
 memset(text,0,sizeof text);
 assert(fat_read_relative(&v,6,"README.TXT",1,text,3)&&!strcmp(text,"ell"));
 assert(fat_read_relative(&v,6,"EMPTY.TXT",0,0,0));
 assert(!fat_read_relative(&v,6,"README.TXT",4,text,2));
 assert(!fat_read_relative(&v,6,"README.TXT",0,text,FAT_READ_LIMIT+1));
 assert(!fat_read_relative(&v,6,"MODEL.RAM",0,text,1));
 assert(!fat_read_relative(&v,0,"NOTES",0,text,0));
 assert(!fat_stat_relative(&v,0,"NOTES/README.TXT/CHILD",&e));
 unsigned before=reads;
 const char *invalid[]={"../MODEL.RAM","NOTES/../MODEL.RAM","/MODEL.RAM","NOTES//README.TXT","NOTES/","NOTES/./README.TXT","C:MODEL.RAM","NOTES\\\\README.TXT","A/B/C/D/E/F/G/H/I","NOTES/%2e%2e"};
 for(unsigned i=0;i<sizeof invalid/sizeof invalid[0];i++)assert(!fat_stat_relative(&v,0,invalid[i],&e));
 assert(reads==before);
 assert(!fat_stat_relative(&v,0,"TOOLONGGG.TXT",&e));
 /* Product browser uses the same real sectors; rename test root entry to DOCS. */
 assert(rd(fp,rl,work));memcpy(work+32,"DOCS       ",11);assert(wr(fp,rl,work)&&fl(fp));
 d=block_cache(cache,raw);AdeFiles browser={0};unsigned saved_writes=writes;
 assert(ade_files_mount(&browser,d)&&browser.count==2&&!browser.volume.geometry.dev.write);
 assert(ade_files_match(&browser.entries[0],"readme")&&!ade_files_match(&browser.entries[0],"MODEL"));
 assert(ade_files_open(&browser,0)&&browser.preview_open&&browser.preview_bytes==5&&!strcmp(browser.preview,"hello"));
 assert(ade_files_back(&browser)&&!browser.preview_open&&browser.preview[0]==0);
 assert(ade_files_open(&browser,1)&&browser.preview_open&&browser.preview_bytes==0);
 assert(ade_files_back(&browser)&&ade_files_refresh(&browser)&&writes==saved_writes);
 /* Long names use real VFAT directory slots, with an ASCII short alias. */
 const uint16_t long_name[]={'K',0x1ebf,' ','h','o',0x1ea1,'c','h',' ','t','h',0xe1,'n','g','.','t','x','t'};
 lfn_fixture(dir+128,"KEHOAC~1TXT",long_name,sizeof long_name/sizeof long_name[0]);
 entry(dir+192,"KEHOAC~1TXT",32,7,5);
 assert(wr(fp,rl+4,dir)&&fl(fp));d=block_cache(cache,raw);assert(fat_mount(&v,d,base,n));
 assert(fat_stat_relative(&v,6,"Kế hoạch tháng.txt",&e)&&!strcmp(e.name,"Kế hoạch tháng.txt")&&!strcmp(e.short_name,"KEHOAC~1.TXT"));
 assert(fat_read_relative(&v,6,"Kế hoạch tháng.txt",0,text,5)&&!memcmp(text,"hello",5));
 assert(fat_stat_relative(&v,6,"kehoac~1.txt",&e));
 assert(ade_files_mount(&browser,d)&&browser.count==3&&ade_files_match(&browser.entries[2],"hoạch"));
 assert(ade_files_open(&browser,2)&&browser.preview_open&&!strcmp(browser.preview,"hello"));assert(ade_files_back(&browser));
 dir[128+13]^=1;assert(wr(fp,rl+4,dir)&&fl(fp));d=block_cache(cache,raw);assert(fat_mount(&v,d,base,n));
 assert(!fat_stat_relative(&v,6,"Kế hoạch tháng.txt",&e));
 assert(fat_stat_relative(&v,6,"KEHOAC~1.TXT",&e)&&!strcmp(e.name,e.short_name));
 memset(dir+128,0,96);
 /* Multi-page UTF-8 document crosses the 2048-byte boundary at a scalar. */
 unsigned char chain[512],saved_chain[512],long_data[2560];memset(long_data,'A',sizeof long_data);
 memcpy(long_data+2047,"ếtail",7);
 assert(rd(fp,flba,saved_chain));memcpy(chain,saved_chain,512);
 for(unsigned c=8;c<=12;c++){unsigned next=c==12?0x0fffffff:c+1;for(unsigned j=0;j<4;j++)chain[4*c+j]=(unsigned char)(next>>(8*j));}
 entry(dir+128,"LONG    TXT",32,8,2054);assert(wr(fp,flba,chain)&&wr(fp,rl+4,dir));
 for(unsigned i=0;i<5;i++)assert(wr(fp,rl+6+i,long_data+512*i));
 assert(fl(fp));d=block_cache(cache,raw);
 assert(ade_files_mount(&browser,d)&&browser.count==3);
 assert(ade_files_open(&browser,2)&&browser.preview_total==2054&&browser.preview_bytes==2050&&browser.preview_partial);
 assert(!memcmp(browser.preview+2047,"ế",3));
 assert(ade_files_next(&browser)&&browser.preview_start==2050&&browser.preview_bytes==4&&!strcmp(browser.preview,"tail")&&!browser.preview_partial);
 assert(!ade_files_next(&browser));assert(ade_files_previous(&browser)&&browser.preview_start==0&&browser.preview_bytes==2050);
 assert(ade_files_back(&browser)&&!browser.preview_open&&!browser.preview_path[0]);
 memset(dir+128,0,32);assert(wr(fp,flba,saved_chain)&&wr(fp,rl+4,dir)&&fl(fp));
 puts("PASS complete paged UTF-8 document access and scalar boundary");
 /* Duplicate names fail closed; a directory alias to the root is refused. */
 entry(dir+128,"README  TXT",32,7,5);entry(dir+160,"ROOT       ",16,2,0);
 assert(wr(fp,rl+4,dir)&&fl(fp));d=block_cache(cache,raw);assert(fat_mount(&v,d,base,n));
 assert(!fat_stat_relative(&v,6,"README.TXT",&e));
 assert(!fat_stat_relative(&v,6,"ROOT",&e));
 memset(dir+128,0,64);assert(wr(fp,rl+4,dir));
 assert(rd(fp,flba,work));work[28]=7;work[29]=work[30]=work[31]=0;
 assert(wr(fp,flba,work)&&fl(fp));d=block_cache(cache,raw);assert(fat_mount(&v,d,base,n));
 assert(!fat_read_relative(&v,6,"README.TXT",0,text,5));
 assert(wr(fp,rl,root)&&wr(fp,flba,fat)&&fl(fp));
 puts("PASS scoped relative FAT lookup, nested directories, bounded reads and traversal rejection");
}
int main(int argc,char**argv){assert(argc==2);FILE*fp=fopen(argv[1],"r+b");assert(fp&&!fseek(fp,0,SEEK_END));BlockDevice raw={rd,fp,(uint64_t)ftell(fp)/512,0,wr,fl};BlockCache cache;BlockDevice d=block_cache(&cache,raw);unsigned char a[512],b[512];assert(d.read(d.ctx,0,a)&&d.read(d.ctx,0,b)&&!memcmp(a,b,512)&&reads==1&&cache.hits==1);uint64_t base,n;assert(gpt_partition(d,&base,&n));FatVolume volume;unsigned seen=0;assert(fat_mount(&volume,d,base,n));assert(fat_list(&volume,0,seen_model,&seen)&&seen==1);assert(!fat_list(&volume,1,seen_model,&seen));
 /* Exercise mount independent of the model entry, then restore the disposable image. */
 uint64_t root_lba=volume.geometry.data+(uint64_t)(volume.root-2)*volume.geometry.spc;
 assert(rd(fp,root_lba,a));memcpy(b,a,512);b[0]=0xe5;
 assert(wr(fp,root_lba,b)&&fl(fp));d=block_cache(&cache,raw);
 assert(fat_mount(&volume,d,base,n));seen=0;
 assert(fat_list(&volume,0,seen_model,&seen)&&seen==0);
 FatFile missing;assert(!fat_model(&missing,d,base,n));
 assert(wr(fp,root_lba,a)&&fl(fp));d=block_cache(&cache,raw);
 assert(fat_mount(&volume,d,base,n));
 /* Reject a cyclic directory before invoking any visitor. */
 assert(volume.root==2);assert(rd(fp,volume.geometry.fat,a));memcpy(b,a,512);
 b[8]=2;b[9]=b[10]=b[11]=0;
 assert(wr(fp,volume.geometry.fat,b)&&fl(fp));d=block_cache(&cache,raw);
 assert(fat_mount(&volume,d,base,n));seen=0;
 assert(!fat_list(&volume,0,seen_model,&seen)&&seen==0);
 assert(wr(fp,volume.geometry.fat,a)&&fl(fp));d=block_cache(&cache,raw);
 assert(fat_mount(&volume,d,base,n));seen=0;
 assert(fat_list(&volume,0,seen_model,&seen)&&seen==1);
 relative_tests(fp,raw,&cache,base,n);d=block_cache(&cache,raw);
 FatFile f;assert(fat_model(&f,d,base,n)&&f.bytes==1536);unsigned char data[1536],expected[1536];for(unsigned i=0;i<1536;i++)expected[i]=i%251;assert(fat_read(&f,0,data,sizeof data)&&!memcmp(data,expected,sizeof data));assert(fat_read(&f,511,data,800)&&!memcmp(data,expected+511,800));assert(!fat_read(&f,1536,data,1));assert(!fat_read(&f,0,0,1));memset(data,0xab,700);assert(fat_write(&f,499,data,700));memset(expected+499,0xab,700);assert(fat_read(&f,0,data,1536)&&!memcmp(data,expected,1536));assert(writes>=3&&flushes>=3);assert(!fat_write(&f,1500,data,100));
 /* Make the file fragmented by swapping physical cluster payloads and FAT links. */
 uint64_t l=f.data+1;assert(rd(fp,l+1,a)&&rd(fp,l+2,b)&&wr(fp,l+1,b)&&wr(fp,l+2,a));assert(rd(fp,f.fat,a));a[12]=5;a[16]=0xff;a[17]=0xff;a[18]=0xff;a[19]=0x0f;a[20]=4;a[21]=a[22]=a[23]=0;assert(wr(fp,f.fat,a)&&fl(fp));d=block_cache(&cache,raw);assert(fat_model(&f,d,base,n));assert(fat_read(&f,0,data,1536)&&!memcmp(data,expected,1536));
 /* Reject cyclic FAT chain, CRC tampering and invalidate failed writes. */
 assert(rd(fp,f.fat,a));a[16]=3;a[17]=a[18]=a[19]=0;assert(wr(fp,f.fat,a)&&fl(fp));d=block_cache(&cache,raw);assert(!fat_model(&f,d,base,n));assert(rd(fp,1,a));a[16]^=1;assert(wr(fp,1,a)&&fl(fp));d=block_cache(&cache,raw);assert(!gpt_partition(d,&base,&n));failflush=1;assert(!d.write(d.ctx,0,a));assert(!(cache.valid&1));fclose(fp);puts("PASS GPT CRC, FAT32 cross-sector and fragmented reads, bounded overwrite, loop rejection, cache write/flush failure");}
