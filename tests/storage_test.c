#include "storage.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned reads,writes,flushes;static int failflush;
static int rd(void*c,uint64_t l,unsigned char*b){reads++;return !fseek(c,(long)(l*512),SEEK_SET)&&fread(b,1,512,c)==512;}
static int wr(void*c,uint64_t l,const unsigned char*b){writes++;return !fseek(c,(long)(l*512),SEEK_SET)&&fwrite(b,1,512,c)==512;}
static int fl(void*c){flushes++;return !fflush(c)&&!failflush;}
static int seen_model(void*ctx,const FatEntry*e){if(!strcmp(e->name,"MODEL.RAM")){assert(e->bytes==1536&&!e->directory);(*(unsigned*)ctx)++;}return 1;}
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
 FatFile f;assert(fat_model(&f,d,base,n)&&f.bytes==1536);unsigned char data[1536],expected[1536];for(unsigned i=0;i<1536;i++)expected[i]=i%251;assert(fat_read(&f,0,data,sizeof data)&&!memcmp(data,expected,sizeof data));assert(fat_read(&f,511,data,800)&&!memcmp(data,expected+511,800));assert(!fat_read(&f,1536,data,1));assert(!fat_read(&f,0,0,1));memset(data,0xab,700);assert(fat_write(&f,499,data,700));memset(expected+499,0xab,700);assert(fat_read(&f,0,data,1536)&&!memcmp(data,expected,1536));assert(writes>=3&&flushes>=3);assert(!fat_write(&f,1500,data,100));
 /* Make the file fragmented by swapping physical cluster payloads and FAT links. */
 uint64_t l=f.data+1;assert(rd(fp,l+1,a)&&rd(fp,l+2,b)&&wr(fp,l+1,b)&&wr(fp,l+2,a));assert(rd(fp,f.fat,a));a[12]=5;a[16]=0xff;a[17]=0xff;a[18]=0xff;a[19]=0x0f;a[20]=4;a[21]=a[22]=a[23]=0;assert(wr(fp,f.fat,a)&&fl(fp));d=block_cache(&cache,raw);assert(fat_model(&f,d,base,n));assert(fat_read(&f,0,data,1536)&&!memcmp(data,expected,1536));
 /* Reject cyclic FAT chain, CRC tampering and invalidate failed writes. */
 assert(rd(fp,f.fat,a));a[16]=3;a[17]=a[18]=a[19]=0;assert(wr(fp,f.fat,a)&&fl(fp));d=block_cache(&cache,raw);assert(!fat_model(&f,d,base,n));assert(rd(fp,1,a));a[16]^=1;assert(wr(fp,1,a)&&fl(fp));d=block_cache(&cache,raw);assert(!gpt_partition(d,&base,&n));failflush=1;assert(!d.write(d.ctx,0,a));assert(!(cache.valid&1));fclose(fp);puts("PASS GPT CRC, FAT32 cross-sector and fragmented reads, bounded overwrite, loop rejection, cache write/flush failure");}
