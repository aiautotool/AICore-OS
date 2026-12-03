#ifndef ADE_FILES_BROWSER_H
#define ADE_FILES_BROWSER_H
#include "storage.h"
#define ADE_FILES_CAP 64u
#define ADE_FILES_PATH_CAP (FAT_PATH_DEPTH*FAT_NAME_CAP+1u)
#define ADE_FILES_PREVIEW_CAP 2048u
typedef enum {ADE_FILES_NONE,ADE_FILES_READY,ADE_FILES_IO,ADE_FILES_UNSUPPORTED,ADE_FILES_TRUNCATED} AdeFilesStatus;
typedef struct {
 FatVolume volume;uint32_t scope;
 FatEntry entries[ADE_FILES_CAP];unsigned count,selected,partial,depth;
 char path[ADE_FILES_PATH_CAP],preview[ADE_FILES_PREVIEW_CAP+1];
 unsigned preview_open,preview_bytes,preview_partial;
 AdeFilesStatus status;
} AdeFiles;
static inline void ade_files_clear_preview(AdeFiles *b){
 for(unsigned i=0;i<sizeof b->preview;i++)b->preview[i]=0;
 b->preview_open=b->preview_bytes=b->preview_partial=0;
}
static inline int ade_files_collect(void *ctx,const FatEntry *e){
 AdeFiles *b=ctx;
 if(b->count>=ADE_FILES_CAP){b->partial=1;return 0;}
 b->entries[b->count++]=*e;return 1;
}
static inline int ade_files_refresh(AdeFiles *b){
 b->count=b->selected=b->partial=0;ade_files_clear_preview(b);
 if(!b->scope||!fat_list_relative(&b->volume,b->scope,b->path,ade_files_collect,b)){
  b->count=0;b->status=ADE_FILES_IO;return 0;
 }
 b->status=b->partial?ADE_FILES_TRUNCATED:ADE_FILES_READY;return 1;
}
static inline int ade_files_mount(AdeFiles *b,BlockDevice d){
 b->scope=0;b->path[0]=0;b->depth=0;b->count=b->selected=0;
 ade_files_clear_preview(b);
 d.write=0;d.flush=0;
 uint64_t base,n;FatEntry docs;
 if(!gpt_partition(d,&base,&n)||!fat_mount(&b->volume,d,base,n)||
    !fat_stat_relative(&b->volume,0,"DOCS",&docs)||!docs.directory){
  b->status=ADE_FILES_UNSUPPORTED;return 0;
 }
 b->scope=docs.cluster;return ade_files_refresh(b);
}
static inline int ade_files_child(const AdeFiles*b,const FatEntry*e,char out[ADE_FILES_PATH_CAP]){
 unsigned n=0,j=0;while(b->path[n]&&n+1<ADE_FILES_PATH_CAP){out[n]=b->path[n];n++;}
 if(b->path[n])return 0;
 if(n){if(n+1>=ADE_FILES_PATH_CAP)return 0;out[n++]='/';}
 while(j<sizeof e->name&&e->name[j]&&n+1<ADE_FILES_PATH_CAP)out[n++]=e->name[j++];
 if(j==sizeof e->name||e->name[j]||!j)return 0;
 out[n]=0;return 1;
}
static inline unsigned ade_files_lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static inline int ade_files_match(const FatEntry *e,const char*q){
 if(!*q)return 1;
 for(unsigned i=0;e->name[i];i++){
  unsigned j=0;while(e->name[i+j]&&q[j]&&ade_files_lower((unsigned char)e->name[i+j])==ade_files_lower((unsigned char)q[j]))j++;
  if(!q[j])return 1;
 }
 return 0;
}
static inline int ade_files_text(const char *s){
 unsigned n=0;while(s[n])n++;
 return (n>=4&&s[n-4]=='.'&&((ade_files_lower(s[n-3])=='t'&&ade_files_lower(s[n-2])=='x'&&ade_files_lower(s[n-1])=='t')||
 (ade_files_lower(s[n-3])=='l'&&ade_files_lower(s[n-2])=='o'&&ade_files_lower(s[n-1])=='g'))) ||
 (n>=3&&s[n-3]=='.'&&ade_files_lower(s[n-2])=='m'&&ade_files_lower(s[n-1])=='d');
}
static inline int ade_files_open(AdeFiles*b,unsigned index){
 if(!b->scope||index>=b->count)return 0;
 FatEntry e=b->entries[index];char next[ADE_FILES_PATH_CAP];
 if(!ade_files_child(b,&e,next)){b->status=ADE_FILES_UNSUPPORTED;return 0;}
 ade_files_clear_preview(b);
 if(e.directory){
  if(b->depth>=FAT_PATH_DEPTH){b->status=ADE_FILES_UNSUPPORTED;return 0;}
  char old[ADE_FILES_PATH_CAP];unsigned i=0;do{old[i]=b->path[i];}while(b->path[i++]);
  i=0;do{b->path[i]=next[i];}while(next[i++]);
  if(ade_files_refresh(b)){b->depth++;return 1;}
  i=0;do{b->path[i]=old[i];}while(old[i++]);
  ade_files_refresh(b);b->status=ADE_FILES_IO;return 0;
 }
 if(!ade_files_text(e.name)){b->status=ADE_FILES_UNSUPPORTED;return 0;}
 unsigned n=e.bytes>ADE_FILES_PREVIEW_CAP?ADE_FILES_PREVIEW_CAP:e.bytes;
 if(!fat_read_relative(&b->volume,b->scope,next,0,b->preview,n)){ade_files_clear_preview(b);b->status=ADE_FILES_IO;return 0;}
 /* Text is untrusted data: no embedded controls, NUL or executable action. */
 for(unsigned i=0;i<n;i++){
  unsigned c=(unsigned char)b->preview[i];
  if(c=='\r')b->preview[i]=' ';
  else if(c=='\t')b->preview[i]=' ';
  else if(c<32&&c!='\n'){ade_files_clear_preview(b);b->status=ADE_FILES_UNSUPPORTED;return 0;}
  else if(c==127)b->preview[i]='?';
 }
 b->preview[n]=0;b->preview_open=1;b->preview_bytes=n;b->preview_partial=e.bytes>n;b->status=ADE_FILES_READY;return 1;
}
static inline int ade_files_back(AdeFiles*b){
 if(b->preview_open){ade_files_clear_preview(b);b->status=b->partial?ADE_FILES_TRUNCATED:ADE_FILES_READY;return 1;}
 if(!b->depth)return 0;
 unsigned n=0;while(b->path[n])n++;
 while(n&&b->path[n-1]!='/')n--;
 b->path[n?n-1:0]=0;b->depth--;
 return ade_files_refresh(b);
}
#endif
