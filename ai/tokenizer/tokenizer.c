#include "tokenizer.h"
#include "rest.h"
/* ATK1: 8 u32 header, byte IDs, offsets, sorted (left,right,rank,result),
   Unicode class ranges (start,end,class), raw byte vocabulary. Little endian. */
#define MAGIC 0x314b5441u
#define MAX_TEXT 1024
int tok_open(Tok *t,const void *p,size_t len){
 *t=(Tok){0};if(!p||len<32||((uintptr_t)p&3))return 0;const uint32_t *h=p;
 if(h[0]!=MAGIC||h[1]>len||h[1]<32||!h[2]||h[2]>200000||h[3]>1000000||h[4]>10000||h[5]>=h[2]||h[6]>=h[2]||h[7]>=h[2])return 0;
 size_t base=32+1024+4ull*(h[2]+1)+16ull*h[3]+12ull*h[4];if(base>h[1])return 0;
 t->bytes=h+8;t->offset=t->bytes+256;t->merges=t->offset+h[2]+1;t->ranges=t->merges+4*h[3];t->data=(const unsigned char*)(t->ranges+3*h[4]);t->size=h[1];
 unsigned d=h[1]-base;for(unsigned i=0;i<256;i++)if(t->bytes[i]>=h[2])return 0;
 if(t->offset[0]||t->offset[h[2]]!=d)return 0;
 for(unsigned i=0;i<h[2];i++)if(t->offset[i]>t->offset[i+1])return 0;
 for(unsigned i=0;i<h[3];i++){const uint32_t*m=t->merges+4*i;if(m[0]>=h[2]||m[1]>=h[2]||m[3]>=h[2]||m[2]>=h[3])return 0;if(i&&(m[-4]>m[0]||(m[-4]==m[0]&&m[-3]>=m[1])))return 0;}
 for(unsigned i=0;i<h[4];i++){const uint32_t*r=t->ranges+3*i;if(r[0]>r[1]||r[1]>0x10ffff||r[2]>3||(i&&r[-2]>=r[0]))return 0;}
 t->h=h;t->kind=1;t->chat_kind=1;return 1;
}
static const uint32_t *merge(const Tok*t,unsigned a,unsigned b){unsigned lo=0,hi=t->h[3];while(lo<hi){unsigned m=(lo+hi)/2;const uint32_t*p=t->merges+4*m;if(p[0]<a||(p[0]==a&&p[1]<b))lo=m+1;else hi=m;}if(lo==t->h[3])return 0;const uint32_t*p=t->merges+4*lo;return p[0]==a&&p[1]==b?p:0;}
static int piece(const Tok*t,const unsigned char*s,unsigned n,unsigned*out,unsigned cap){unsigned ids[MAX_TEXT];if(n>MAX_TEXT)return -1;for(unsigned i=0;i<n;i++)ids[i]=t->bytes[s[i]];while(n>1){unsigned rank=~0u,a=0,b=0,r=0;for(unsigned i=0;i+1<n;i++){const uint32_t*m=merge(t,ids[i],ids[i+1]);if(m&&m[2]<rank){rank=m[2];a=m[0];b=m[1];r=m[3];}}if(rank==~0u)break;unsigned w=0;for(unsigned i=0;i<n;i++){if(i+1<n&&ids[i]==a&&ids[i+1]==b){ids[w++]=r;i++;}else ids[w++]=ids[i];}n=w;}if(n>cap)return -1;for(unsigned i=0;i<n;i++)out[i]=ids[i];return (int)n;}
static unsigned cp(const unsigned char*s,unsigned n,unsigned *v){if(!n)return 0;unsigned c=*s,k=1;if(c<128){*v=c;return 1;}if(c>=0xc2&&c<=0xdf){k=2;c&=31;}else if(c>=0xe0&&c<=0xef){k=3;c&=15;}else if(c>=0xf0&&c<=0xf4){k=4;c&=7;}else return 0;if(k>n)return 0;for(unsigned i=1;i<k;i++){if((s[i]&192)!=128)return 0;c=(c<<6)|(s[i]&63);}if((k==3&&c<0x800)||(k==4&&c<0x10000)||(c>=0xd800&&c<=0xdfff)||c>0x10ffff)return 0;*v=c;return k;}
static unsigned cat(const Tok*t,unsigned c){unsigned lo=0,hi=t->h[4];while(lo<hi){unsigned m=(lo+hi)/2;const uint32_t*r=t->ranges+3*m;if(c<r[0])hi=m;else if(c>r[1])lo=m+1;else return r[2];}return 0;}
static unsigned low(unsigned x){return x>=65&&x<=90?x+32:x;}
int tok_encode(const Tok*t,const char*text,unsigned*out,unsigned cap){if(!t->h)return -1;if(t->encode)return t->encode(t,text,out,cap);const unsigned char*s=(const unsigned char*)text;unsigned len=0;while(s[len]){if(len==MAX_TEXT)return -1;len++;}unsigned off[MAX_TEXT+1],c[MAX_TEXT],kind[MAX_TEXT],n=0;for(unsigned i=0;i<len;){unsigned v,k=cp(s+i,len-i,&v);if(!k)return -1;off[n]=i;c[n]=v;kind[n++]=cat(t,v);i+=k;}off[n]=len;unsigned i=0,w=0;while(i<n){unsigned j=i,k=kind[i];
 /* Qwen2/3 regex: contractions, optional prefix + letters, single digits,
    punctuation + CR/LF, whitespace with newline and trailing lookahead. */
 if(c[i]=='\''&&i+1<n){unsigned a=low(c[i+1]),b=i+2<n?low(c[i+2]):0;if(a=='s'||a=='t'||a=='m'||a=='d')j=i+2;else if((a=='r'&&b=='e')||(a=='v'&&b=='e')||(a=='l'&&b=='l'))j=i+3;}
 if(j==i&&(k==1||(k!=1&&k!=2&&c[i]!='\r'&&c[i]!='\n'&&i+1<n&&kind[i+1]==1))){j=i+(k!=1);while(j<n&&kind[j]==1)j++;}
 if(j==i&&k==2)j=i+1;
 if(j==i&&(k==0||(c[i]==' '&&i+1<n&&kind[i+1]==0))){j=i+(k!=0);while(j<n&&kind[j]==0)j++;while(j<n&&(c[j]=='\r'||c[j]=='\n'))j++;}
 if(j==i&&k==3){unsigned e=i,last=i;while(e<n&&kind[e]==3){if(c[e]=='\r'||c[e]=='\n')last=e+1;e++;}j=last>i?last:(e<n&&e-i>1?e-1:e);}
 if(j==i)return -1;
 int q=piece(t,s+off[i],off[j]-off[i],out+w,cap-w);if(q<0)return -1;w+=(unsigned)q;i=j;}
 return (int)w;
}
static int append(const Tok*t,const char*s,unsigned*out,unsigned cap,unsigned*w){int n=tok_encode(t,s,out+*w,cap-*w);if(n<0)return 0;*w+=(unsigned)n;return 1;}
int tok_chat(const Tok*t,const char*s,unsigned*out,unsigned cap){if(!t->h||!t->chat_kind||cap<3)return -1;unsigned w=0;out[w++]=t->h[5];/* single user turn, non-thinking */
 char msg[MAX_TEXT+1];unsigned n=0;const char*pre="user\n";while(*pre)msg[n++]=*pre++;while(*s){if(n==MAX_TEXT)return -1;msg[n++]=*s++;}msg[n]=0;
 if(!append(t,msg,out,cap,&w)||w+3>cap)return -1;
 out[w++]=t->h[6];if(!append(t,"\n",out,cap,&w)||w==cap)return -1;out[w++]=t->h[5];if(!append(t,"assistant\n",out,cap,&w))return -1;
 /* Think tags are added tokens in official Qwen3. Packed as ordinary special IDs in offsets; find literal tags through vocab bytes. */
 const char*tags[]={"<think>","</think>"};for(unsigned k=0;k<2;k++){unsigned id=0;for(;id<t->h[2];id++){unsigned a=t->offset[id],b=t->offset[id+1],i=0;while(a+i<b&&tags[k][i]&&t->data[a+i]==(unsigned char)tags[k][i])i++;if(a+i==b&&!tags[k][i])break;}if(id==t->h[2]||w==cap)return -1;out[w++]=id;if(!append(t,"\n\n",out,cap,&w))return -1;}return (int)w;}
int tok_stop(const Tok*t,unsigned id){return t->h&&(id==t->h[6]||id==t->h[7]);}
/* Emit only complete UTF-8 codepoints; incomplete bytes wait for the next token.
   Invalid bytes (including NUL) are replaced exactly as in the batch decoder. */
static int drain(TokDecoder*d,char*out,unsigned cap,unsigned*w,int final){
 while(d->n){unsigned b=d->pending[0],need=b>=0xc2&&b<=0xdf?2:b>=0xe0&&b<=0xef?3:b>=0xf0&&b<=0xf4?4:1;
  if(d->n<need&&!final)return 1;
  unsigned v,k=cp(d->pending,d->n,&v),take=k?k:1;
  if(!k||!v){if(cap-*w<=3)return 0;out[(*w)++]=(char)0xef;out[(*w)++]=(char)0xbf;out[(*w)++]=(char)0xbd;}
  else {if(cap-*w<=k)return 0;for(unsigned j=0;j<k;j++)out[(*w)++]=d->pending[j];}
  d->n-=take;for(unsigned j=0;j<d->n;j++)d->pending[j]=d->pending[j+take];
 }return 1;
}
int tok_decode_part(const Tok*t,TokDecoder*d,unsigned id,int final,char*out,unsigned cap){
 if(!t->h||!cap||d->n>3)return -1;
 unsigned w=0;
 if(final){if(!drain(d,out,cap,&w,1))return -1;}
 else {if(id>=t->h[2])return -1;if(!tok_stop(t,id)&&id!=t->h[5]&&(!t->types||(t->types[id*4]!=3&&t->types[id*4]!=5)))for(unsigned j=t->offset[id];j<t->offset[id+1];j++){
  d->pending[d->n++]=t->data[j];if(!drain(d,out,cap,&w,0))return -1;
 }}out[w]=0;return (int)w;
}
int tok_decode(const Tok*t,const unsigned*ids,unsigned n,char*out,unsigned cap){
 TokDecoder d={{0},0};unsigned w=0;for(unsigned i=0;i<n;i++){int k=tok_decode_part(t,&d,ids[i],0,out+w,cap-w);if(k<0)return -1;w+=k;}
 int k=tok_decode_part(t,&d,0,1,out+w,cap-w);return k<0?-1:(int)w+k;
}
