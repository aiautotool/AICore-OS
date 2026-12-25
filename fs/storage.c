#include "storage.h"
static void copy(void *dst,const void*src,unsigned n){unsigned char*d=dst;const unsigned char*s=src;while(n--)*d++=*s++;}
static unsigned u16(const unsigned char*b){return b[0]|(unsigned)b[1]<<8;}
static uint32_t u32(const unsigned char*b){return u16(b)|(uint32_t)u16(b+2)<<16;}
static uint64_t u64(const unsigned char*b){return u32(b)|(uint64_t)u32(b+4)<<32;}
static int match(const unsigned char*b,const char*s,unsigned n){while(n--)if(*b++!=(unsigned char)*s++)return 0;return 1;}
static int rd(BlockDevice d,uint64_t l,unsigned char*b){return d.read&&l<d.sectors&&d.read(d.ctx,l,b);}
static int cached(void*v,uint64_t l,unsigned char*b){BlockCache*c=v;unsigned i=l%CACHE_SLOTS;if(l>=c->dev.sectors)return 0;if((c->valid&(1u<<i))&&c->tag[i]==l)c->hits++;else{c->misses++;c->valid&=~(1u<<i);if(!rd(c->dev,l,c->data[i]))return 0;c->tag[i]=l;c->valid|=1u<<i;}copy(b,c->data[i],512);return 1;}
static int many(void*v,uint64_t l,unsigned char*b,unsigned n){BlockCache*c=v;if(l>=c->dev.sectors||n>c->dev.sectors-l||!n||n>128)return 0;if(c->dev.read_many&&n>1)return c->dev.read_many(c->dev.ctx,l,b,n);while(n--){if(!cached(v,l++,b))return 0;b+=512;}return 1;}
static int write(void*v,uint64_t l,const unsigned char*b){BlockCache*c=v;unsigned i=l%CACHE_SLOTS;if(l>=c->dev.sectors||!c->dev.write||!c->dev.flush)return 0;c->valid&=~(1u<<i);if(!c->dev.write(c->dev.ctx,l,b)||!c->dev.flush(c->dev.ctx))return 0;copy(c->data[i],b,512);c->tag[i]=l;c->valid|=1u<<i;return 1;}
static int flush(void*v){BlockCache*c=v;return c->dev.flush&&c->dev.flush(c->dev.ctx);}
BlockDevice block_cache(BlockCache*c,BlockDevice d){c->dev=d;c->valid=0;c->hits=c->misses=0;return (BlockDevice){cached,c,d.sectors,many,d.write&&d.flush?write:0,d.flush?flush:0};}
static uint32_t crc(uint32_t c,const unsigned char*b,unsigned n){while(n--){c^=*b++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return c;}
int gpt_partition(BlockDevice d,uint64_t*base,uint64_t*size){unsigned char b[512];if(!rd(d,1,b)||!match(b,"EFI PART",8)||u32(b+8)!=0x10000||u64(b+24)!=1)return 0;unsigned n=u32(b+12),saved=u32(b+16);if(n<92||n>512)return 0;for(unsigned i=16;i<20;i++)b[i]=0;if(~crc(~0u,b,n)!=saved)return 0;uint64_t first=u64(b+40),last=u64(b+48),table=u64(b+72);unsigned entries=u32(b+80),esz=u32(b+84),expected=u32(b+88);if(!entries||entries>128||esz!=128||first>last||last>=d.sectors||table<2||table>=first||((entries+3)/4)>first-table)return 0;uint32_t c=~0u;uint64_t start=0,end=0;static const char basic[16]={0xa2,0xa0,0xd0,0xeb,0xe5,0xb9,0x33,0x44,0x87,0xc0,0x68,0xb6,0xb7,0x26,0x99,0xc7};static const char esp[16]={0x28,0x73,0x2a,0xc1,0x1f,0xf8,0xd2,0x11,0xba,0x4b,0,0xa0,0xc9,0x3e,0xc9,0x3b};for(unsigned i=0;i<entries;i+=4){if(!rd(d,table+i/4,b))return 0;unsigned k=entries-i<4?entries-i:4;c=crc(c,b,k*128);for(unsigned j=0;j<k;j++){unsigned char*p=b+j*128;if(!start&&(match(p,basic,16)||match(p,esp,16))){start=u64(p+32);end=u64(p+40);if(start<first||end>last||end<start)return 0;}}}if(~c!=expected||!start)return 0;*base=start;*size=end-start+1;return 1;}
static int valid(const FatFile*f,uint32_t c){return c>=2&&c-2<f->clusters;}
static uint32_t next(const FatFile*f,uint32_t c){unsigned char b[512];if(!valid(f,c)||!rd(f->dev,f->fat+c/128,b))return 0;return u32(b+4*(c%128))&0xfffffff;}
static uint64_t sector(const FatFile*f,uint32_t c){return f->data+(uint64_t)(c-2)*f->spc;}
int fat_mount(FatVolume*v,BlockDevice d,uint64_t base,uint64_t size){if(!v)return 0;v->root=0;unsigned char b[512];if(base>=d.sectors||size>d.sectors-base||!rd(d,base,b)||u16(b+510)!=0xaa55||u16(b+11)!=512||u16(b+17)||u16(b+22)||u16(b+19)||u16(b+42))return 0;unsigned spc=b[13],res=u16(b+14),nf=b[16];uint32_t total=u32(b+32),fat=u32(b+36),root=u32(b+44);uint64_t overhead=res+(uint64_t)nf*fat;if(!spc||spc>128||(spc&(spc-1))||!res||!nf||nf>2||!fat||total>size||overhead>=total)return 0;uint32_t clusters=(total-overhead)/spc;if(clusters<65525||clusters>=0xffffff5||(uint64_t)fat*128<clusters+2)return 0;unsigned flags=u16(b+40),active=flags&128?flags&15:0;if(active>=nf)return 0;FatFile *f=&v->geometry;*f=(FatFile){d,base,base+res+(uint64_t)active*fat,base+overhead,clusters,0,0,spc};if(!valid(f,root))return 0;v->root=root;return 1;}
/* FAT directory names are data. Reject control/bidi characters and ambiguous
 * path syntax, and enforce UTF-8 scalar and byte bounds in both lookup and LFN. */
static int name_scalar(unsigned c){
 return c>=32&&!(c>=127&&c<=159)&&c!='/'&&c!='\\'&&c!=':'&&c!='%'&&c!='*'&&c!='?'&&c!='"'&&c!='<'&&c!='>'&&c!='|'&&
 c!=0x2028&&c!=0x2029&&!(c>=0x202a&&c<=0x202e)&&!(c>=0x2066&&c<=0x2069)&&c!=0x200e&&c!=0x200f&&c!=0x061c&&c!=0xfffe&&c!=0xffff;
}
static unsigned utf8_next(const unsigned char **s){
 const unsigned char *p=*s;unsigned c=*p++,n,min;
 if(c<128){*s=p;return c;}
 if(c>=0xc2&&c<=0xdf){n=1;min=128;c&=31;}
 else if(c>=0xe0&&c<=0xef){n=2;min=2048;c&=15;}
 else if(c>=0xf0&&c<=0xf4){n=3;min=65536;c&=7;}
 else return 0xffffffffu;
 while(n--){unsigned b=*p;if((b&0xc0)!=0x80)return 0xffffffffu;p++;c=(c<<6)|(b&63);}
 if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return 0xffffffffu;
 *s=p;return c;
}
static int name_valid(const char *s){
 const unsigned char *p=(const unsigned char*)s;unsigned n=0,last=0;
 if(!*p||*p==' ')return 0;
 while(*p){unsigned c=utf8_next(&p);if(c==0xffffffffu||!name_scalar(c))return 0;last=c;if(++n>=FAT_NAME_CAP)return 0;}
 return (size_t)(p-(const unsigned char*)s)<FAT_NAME_CAP&&last!=' '&&last!='.';
}
typedef struct {uint16_t unit[260];unsigned total,remaining,checksum;} FatLfn;
static void lfn_reset(FatLfn*l){l->remaining=l->total=0;}
static unsigned sfn_checksum(const unsigned char*p){
 unsigned c=0;for(unsigned i=0;i<11;i++)c=(((c&1)<<7)+(c>>1)+p[i])&255;return c;
}
static void lfn_slot(FatLfn*l,const unsigned char*p){
 unsigned ord=p[0]&31;
 if((p[0]&0xa0)||!ord||ord>20||p[12]||u16(p+26)){lfn_reset(l);return;}
 if(p[0]&64){l->total=l->remaining=ord;l->checksum=p[13];}
 if(!l->remaining||ord!=l->remaining||p[13]!=l->checksum){lfn_reset(l);return;}
 static const unsigned offsets[13]={1,3,5,7,9,14,16,18,20,22,24,28,30};
 for(unsigned i=0;i<13;i++)l->unit[(ord-1)*13+i]=(uint16_t)u16(p+offsets[i]);
 l->remaining--;
}
static int lfn_name(const FatLfn*l,const unsigned char*p,char*out){
 if(!l->total||l->remaining||l->checksum!=sfn_checksum(p))return 0;
 unsigned n=0,ended=0,limit=l->total*13;
 for(unsigned i=0;i<limit;i++){
  unsigned c=l->unit[i];
  if(ended){if(c!=0xffff)return 0;continue;}
  if(!c){ended=1;continue;}
  if(c==0xffff||i>=255)return 0;
  if(c>=0xd800&&c<=0xdbff){
   if(i+1>=limit||i+1>=255)return 0;
   unsigned lo=l->unit[++i];if(lo<0xdc00||lo>0xdfff)return 0;
   c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);
  }else if(c>=0xdc00&&c<=0xdfff)return 0;
  if(!name_scalar(c))return 0;
  unsigned bytes=c<128?1:c<2048?2:c<65536?3:4;
  if(n+bytes>=FAT_NAME_CAP)return 0;
  if(bytes==1)out[n++]=(char)c;
  else if(bytes==2){out[n++]=(char)(0xc0|(c>>6));out[n++]=(char)(0x80|(c&63));}
  else if(bytes==3){out[n++]=(char)(0xe0|(c>>12));out[n++]=(char)(0x80|((c>>6)&63));out[n++]=(char)(0x80|(c&63));}
  else{out[n++]=(char)(0xf0|(c>>18));out[n++]=(char)(0x80|((c>>12)&63));out[n++]=(char)(0x80|((c>>6)&63));out[n++]=(char)(0x80|(c&63));}
 }
 out[n]=0;return name_valid(out);
}
/* Return success only for a complete scan or an explicit visitor stop.
 * Reject cyclic chains before emitting any entries. */
int fat_list(const FatVolume*v,uint32_t dir,FatVisitor visit,void*ctx){
 if(!v||!visit||!v->root)return 0;
 const FatFile*f=&v->geometry;if(!dir)dir=v->root;
 uint32_t c=dir;unsigned count=0;
 while(valid(f,c)&&count<1024){count++;c=next(f,c);}
 if(c<0xffffff8)return 0;
 unsigned char b[512];c=dir;FatLfn lfn={0};
 for(unsigned step=0;step<count;step++,c=next(f,c)){
  if(!valid(f,c))return 0;
  for(unsigned j=0;j<f->spc;j++){
   if(!rd(f->dev,sector(f,c)+j,b))return 0;
   for(unsigned k=0;k<512;k+=32){
    const unsigned char*p=b+k;if(!p[0])return 1;
    if(p[0]==0xe5){lfn_reset(&lfn);continue;}
    if(p[11]==15){lfn_slot(&lfn,p);continue;}
    if(p[0]=='.'||(p[11]&8)){lfn_reset(&lfn);continue;}
    FatEntry e={0};unsigned n=0,bad=0;
    for(unsigned part=0;part<2;part++){
     unsigned start=part?8:0,end=part?11:8;
     while(end>start&&p[end-1]==' ')end--;
     if(part&&end>start)e.short_name[n++]='.';
     for(unsigned i=start;i<end;i++){
      unsigned ch=p[i];if(ch<33||ch>126||ch=='/'||ch=='\\'||ch==':'||ch=='.'){bad=1;break;}
      e.short_name[n++]=(char)ch;
     }
    }
    if(bad||!n||p[0]==' '||!name_valid(e.short_name)){lfn_reset(&lfn);continue;}
    if(!lfn_name(&lfn,p,e.name)){for(unsigned i=0;i<=n;i++)e.name[i]=e.short_name[i];}
    lfn_reset(&lfn);
    e.directory=(p[11]&16)!=0;e.bytes=u32(p+28);
    e.cluster=((uint32_t)u16(p+20)<<16|u16(p+26))&0xfffffff;
    if((e.directory||e.bytes)&&!valid(f,e.cluster))return 0;
    if(!visit(ctx,&e))return 1;
   }
  }
 }
 return 1;
}
/* Parse the entire relative path before disk I/O. */
typedef struct {char part[FAT_PATH_DEPTH][FAT_NAME_CAP];unsigned count;} FatPath;
static unsigned upper(unsigned c){return c>='a'&&c<='z'?c-32:c;}
static int path_parse(const char *s,FatPath *p){
 if(!s||!p)return 0;
 p->count=0;
 while(*s){
  if(p->count>=FAT_PATH_DEPTH)return 0;
  char *out=p->part[p->count];unsigned n=0;
  while(*s&&*s!='/'){if(n+1>=FAT_NAME_CAP)return 0;out[n++]=*s++;}
  out[n]=0;if(!name_valid(out))return 0;
  p->count++;
  if(*s=='/'){s++;if(!*s)return 0;}
 }
 return 1;
}
typedef struct {const char *name;FatEntry entry;unsigned matches;} FatLookup;
static int equal_name(const char*a,const char*b){
 while(*a&&*b&&upper((unsigned char)*a)==upper((unsigned char)*b)){a++;b++;}
 return !*a&&!*b;
}
static int lookup_visit(void *ctx,const FatEntry *e){
 FatLookup *q=ctx;
 if(equal_name(q->name,e->name)||equal_name(q->name,e->short_name)){q->entry=*e;q->matches++;}
 return q->matches<2;
}
static int resolve(const FatVolume*v,uint32_t scope,const char *path,FatEntry *out){
 FatPath p;if(!v||!v->root||!out||!path_parse(path,&p))return 0;
 const FatFile *f=&v->geometry;
 uint32_t dir=scope?scope:v->root,ancestors[FAT_PATH_DEPTH+1];unsigned depth=1;
 if(!valid(f,dir))return 0;
 ancestors[0]=dir;
 FatEntry result={.cluster=dir,.directory=1};
 for(unsigned i=0;i<p.count;i++){
  FatLookup q={.name=p.part[i]};
  if(!fat_list(v,dir,lookup_visit,&q)||q.matches!=1)return 0;
  result=q.entry;
  if(result.cluster){
   if(result.cluster==v->root)return 0;
   for(unsigned j=0;j<depth;j++)if(result.cluster==ancestors[j])return 0;
  }
  if(i+1<p.count){
   if(!result.directory)return 0;
   dir=result.cluster;ancestors[depth++]=dir;
  }
 }
 *out=result;return 1;
}
int fat_stat_relative(const FatVolume*v,uint32_t scope,const char*path,FatEntry*out){
 return resolve(v,scope,path,out);
}
int fat_list_relative(const FatVolume*v,uint32_t scope,const char*path,FatVisitor visit,void*ctx){
 FatEntry e;if(!visit||!resolve(v,scope,path,&e)||!e.directory)return 0;
 return fat_list(v,e.cluster,visit,ctx);
}
int fat_read_relative(const FatVolume*v,uint32_t scope,const char*path,uint64_t off,void*out,size_t n){
 FatEntry e;if(n>FAT_READ_LIMIT||(!out&&n)||!resolve(v,scope,path,&e)||e.directory||
    off>e.bytes||n>e.bytes-off)return 0;
 if(!e.bytes)return e.cluster==0;
 FatFile f=v->geometry;f.first=e.cluster;f.bytes=e.bytes;
 /* Refuse malformed or excessively long chains even for short preview reads. */
 uint64_t cb=(uint64_t)f.spc*512,remaining=(f.bytes+cb-1)/cb;
 if(!remaining||remaining>FAT_READ_CHAIN_LIMIT||remaining>f.clusters)return 0;
 uint32_t c=f.first;
 while(remaining--){
  if(!valid(&f,c)||c==v->root||c==scope)return 0;
  c=next(&f,c);
 }
 if(c<0xffffff8)return 0;
 if(fat_read(&f,off,out,n))return 1;
 /* Never leave partially read document bytes in the caller's buffer on I/O failure. */
 unsigned char *b=out;for(size_t i=0;i<n;i++)b[i]=0;
 return 0;
}
int fat_model(FatFile*f,BlockDevice d,uint64_t base,uint64_t size){
 FatVolume v;if(!f||!fat_mount(&v,d,base,size))return 0;
 *f=v.geometry;uint32_t root=v.root;unsigned char b[512];
for(unsigned step=0;step<1024&&valid(f,root);step++,root=next(f,root)){for(unsigned j=0;j<f->spc;j++){if(!rd(d,sector(f,root)+j,b))return 0;for(unsigned k=0;k<512;k+=32){unsigned char*p=b+k;if(!p[0])return 0;if(p[0]==0xe5||(p[11]&0x18)||p[11]==0x0f)continue;if(match(p,"MODEL   RAM",11)){f->first=((uint32_t)u16(p+20)<<16|u16(p+26))&0xfffffff;f->bytes=u32(p+28);if(f->bytes<48)return 0;uint32_t c=f->first;uint64_t cb=(uint64_t)f->spc*512,n=(f->bytes+cb-1)/cb;if(n>f->clusters)return 0;while(n--){if(!valid(f,c))return 0;c=next(f,c);}return c>=0xffffff8;}}}}return 0;}
static int transfer(const FatFile*f,uint64_t off,void*out,const void*in,size_t n){if(off>f->bytes||n>f->bytes-off||(!out&&!in&&n)||(in&&(!f->dev.write||!f->dev.flush)))return 0;if(!n)return 1;uint32_t c=f->first;uint64_t cb=(uint64_t)f->spc*512;for(uint64_t skip=off/cb;skip--;){c=next(f,c);if(!valid(f,c))return 0;}unsigned pos=off%cb;unsigned char b[512],*p=out;const unsigned char*q=in;while(n){if(!valid(f,c))return 0;uint64_t l=sector(f,c)+pos/512;unsigned start=pos%512,k=512-start;if(k>n)k=n;if(!start&&!in&&f->dev.read_many&&n>=512){unsigned count=(cb-pos)/512;if(count>n/512)count=n/512;if(count>128)count=128;if(!f->dev.read_many(f->dev.ctx,l,p,count))return 0;k=count*512;}else{if(!rd(f->dev,l,b))return 0;if(in){copy(b+start,q,k);if(!f->dev.write(f->dev.ctx,l,b))return 0;}else copy(p,b+start,k);}if(in)q+=k;else p+=k;n-=k;pos+=k;if(pos==cb&&n){c=next(f,c);pos=0;}}return !in||f->dev.flush(f->dev.ctx);}
int fat_read(const FatFile*f,uint64_t o,void*b,size_t n){return transfer(f,o,b,0,n);}
int fat_write(const FatFile*f,uint64_t o,const void*b,size_t n){return transfer(f,o,0,b,n);}
