#include "workspace.h"
static void zero(void*p,size_t n){unsigned char*b=p;while(n--)*b++=0;}
static void copy(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;while(n--)*a++=*b++;}
static uint32_t get32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint64_t get64(const unsigned char*p){return get32(p)|(uint64_t)get32(p+4)<<32;}
static void put32(unsigned char*p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static void put64(unsigned char*p,uint64_t v){for(unsigned i=0;i<8;i++)p[i]=(unsigned char)(v>>(8*i));}
static int same(const unsigned char*p,const char*s,unsigned n){while(n--)if(*p++!=(unsigned char)*s++)return 0;return 1;}
static uint32_t crc(uint32_t c,const unsigned char*p,size_t n){while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return c;}
int ws_marker(const unsigned char*p){if(!p||!same(p,"ACWORK1",8))return 0;for(unsigned i=8;i<512;i++)if(p[i])return 0;return 1;}
static uint64_t bank_sector(unsigned b){return 1+(uint64_t)b*(1+WS_BANK_SECTORS);}
/* Validate complete UTF-8 scalars, rejecting controls and directional overrides. */
static int valid_utf8(const char*s,unsigned n,int filename){
 if(!s&&n)return 0;
 for(unsigned i=0;i<n;){
  unsigned c=(unsigned char)s[i++],v,k,min;
  if(c<128){
   if(filename){if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c==' '||c=='_'||c=='-'||c=='.'))return 0;}
   else if(c!='\n'&&(c<32||c==127))return 0;
   continue;
  }
  if(c>=0xc2&&c<=0xdf){v=c&31;k=1;min=0x80;}
  else if(c>=0xe0&&c<=0xef){v=c&15;k=2;min=0x800;}
  else if(c>=0xf0&&c<=0xf4){v=c&7;k=3;min=0x10000;}
  else return 0;
  if(k>n-i)return 0;
  while(k--){c=(unsigned char)s[i++];if((c&0xc0)!=0x80)return 0;v=(v<<6)|(c&63);}
  if(v<min||v>0x10ffff||(v>=0xd800&&v<=0xdfff)||(v>=0x80&&v<=0x9f)||
     v==0x061c||v==0x200e||v==0x200f||v==0x2028||v==0x2029||
     (v>=0x202a&&v<=0x202e)||(v>=0x2066&&v<=0x2069)||v==0xfeff||
     (v&0xffffu)>=0xfffeu)return 0;
 }
 return 1;
}
static int name_ok(const char*s){
 if(!s||!*s||*s==' '||*s=='.')return 0;
 unsigned n=0;while(n<WS_NAME&&s[n])n++;
 return n<WS_NAME&&s[n-1]!=' '&&s[n-1]!='.'&&valid_utf8(s,n,1);
}
static unsigned lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int name_equal(const char*a,const char*b){while(*a&&*b&&lower((unsigned char)*a)==lower((unsigned char)*b)){a++;b++;}return !*a&&!*b;}
static int text_ok(const char*s,unsigned n){return n<WS_TEXT&&valid_utf8(s,n,0);}
static int records_ok(const WsRecord*r){
 for(unsigned i=0;i<WS_FILES;i++){
  if(r[i].state>2)return 0;
  if(!r[i].state){const unsigned char*p=(const unsigned char*)&r[i];for(unsigned j=0;j<sizeof *r;j++)if(p[j])return 0;continue;}
  if(!name_ok(r[i].name)||!text_ok(r[i].text,r[i].len)||r[i].text[r[i].len])return 0;
  for(unsigned j=0;j<i;j++)if(r[j].state&&name_equal(r[i].name,r[j].name))return 0;
 }
 return 1;
}
static int load_bank(Workspace*w,unsigned bank,WsRecord*out,uint64_t*gen){
 unsigned char h[512];uint64_t l=bank_sector(bank);
 if(!w->dev.read(w->dev.ctx,l,h))return -1;
 if(!same(h,"ACBANK1",8))return 0;
 uint64_t g=get64(h+8);if(!g)return 0;
 unsigned char*p=(unsigned char*)out;
 for(unsigned i=0;i<WS_BANK_SECTORS;i++)if(!w->dev.read(w->dev.ctx,l+1+i,p+512*i))return -1;
 if((~crc(crc(~0u,h+8,8),p,sizeof w->files))!=get32(h+16)||!records_ok(out))return 0;
 *gen=g;return 1;
}
int ws_mount(Workspace*w,BlockDevice d){
 if(!w)return 0;w->ready=0;zero(w->files,sizeof w->files);zero(w->stage,sizeof w->stage);
 unsigned char h[512];if(!d.read||d.sectors!=WS_SECTORS||!d.read(d.ctx,0,h)||!ws_marker(h))return 0;
 w->dev=d;uint64_t a=0,b=0;int x=load_bank(w,0,w->files,&a),y=load_bank(w,1,w->stage,&b);
 /* A read error is not evidence that the other bank is the newest. */
 if(x<0||y<0||(!x&&!y)||(x&&y&&a==b)){zero(w->files,sizeof w->files);zero(w->stage,sizeof w->stage);return 0;}
 if(y&&(!x||b>a)){copy(w->files,w->stage,sizeof w->files);w->bank=1;w->generation=b;}
 else{w->bank=0;w->generation=a;}
 zero(w->stage,sizeof w->stage);w->ready=1;return 1;
}
static int begin(Workspace*w){if(!w||!w->ready||!w->dev.write||!w->dev.flush||w->generation==UINT64_MAX)return 0;copy(w->stage,w->files,sizeof w->files);return 1;}
static int commit(Workspace*w){
 unsigned char h[512];zero(h,sizeof h);uint64_t l=bank_sector(w->bank^1u);
 if(!records_ok(w->stage))return 0;
 /* Invalidate inactive bank, persist payload, then publish commit record. */
 if(!w->dev.write(w->dev.ctx,l,h)||!w->dev.flush(w->dev.ctx))goto fail;
 const unsigned char*p=(const unsigned char*)w->stage;
 for(unsigned i=0;i<WS_BANK_SECTORS;i++)if(!w->dev.write(w->dev.ctx,l+1+i,p+512*i))goto fail;
 if(!w->dev.flush(w->dev.ctx))goto fail;
 copy(h,"ACBANK1",8);put64(h+8,w->generation+1);put32(h+16,~crc(crc(~0u,h+8,8),p,sizeof w->stage));
 if(!w->dev.write(w->dev.ctx,l,h)||!w->dev.flush(w->dev.ctx))goto fail;
 copy(w->files,w->stage,sizeof w->files);w->bank^=1;w->generation++;zero(w->stage,sizeof w->stage);return 1;
fail:
 /* Commit outcome can be uncertain on I/O failure. Reopen before retrying. */
 w->ready=0;zero(w->stage,sizeof w->stage);return 0;
}
int ws_free(const Workspace*w){if(!w||!w->ready)return -1;for(unsigned i=0;i<WS_FILES;i++)if(!w->files[i].state)return (int)i;return -1;}
static int available(const Workspace*w,unsigned idx,const char*name){if(!name_ok(name))return 0;for(unsigned i=0;i<WS_FILES;i++)if(i!=idx&&w->files[i].state&&name_equal(w->files[i].name,name))return 0;return 1;}
static void set_name(WsRecord*r,const char*name){zero(r->name,sizeof r->name);unsigned i=0;while(name[i]){r->name[i]=name[i];i++;}}
int ws_save(Workspace*w,unsigned i,const char*name,const char*text,unsigned n){
 if(!w||!w->ready||i>=WS_FILES||w->files[i].state==2||!available(w,i,name)||!text_ok(text,n)||!begin(w))return 0;
 WsRecord*r=&w->stage[i];zero(r,sizeof *r);r->state=1;r->len=n;set_name(r,name);copy(r->text,text,n);return commit(w);
}
int ws_move(Workspace*w,unsigned i,unsigned state){
 if(!w||!w->ready||i>=WS_FILES||!((w->files[i].state==1&&state==2)||(w->files[i].state==2&&(state==0||state==1)))||!begin(w))return 0;
 if(!state)zero(&w->stage[i],sizeof w->stage[i]);else w->stage[i].state=state;
 return commit(w);
}
int ws_copy(Workspace*w,unsigned i,const char*name){
 if(!w||!w->ready||i>=WS_FILES||w->files[i].state!=1)return 0;
 int free=ws_free(w);return free>=0&&ws_save(w,(unsigned)free,name,w->files[i].text,w->files[i].len);
}
int ws_rename(Workspace*w,unsigned i,const char*name){
 if(!w||!w->ready||i>=WS_FILES||w->files[i].state!=1||!available(w,i,name)||!begin(w))return 0;
 set_name(&w->stage[i],name);return commit(w);
}
