#include "gguf_tokenizer.h"
#include "unicode_ranges.h"
/* Bounded metadata reader. Only Qwen3's qwen2 GPT-2 byte BPE is supported. */
typedef struct {const unsigned char *p;size_t n;int bad;} C;
typedef struct {const unsigned char*p;unsigned n;} S;
static const unsigned char *take(C*c,size_t n){if(c->bad||n>c->n){c->bad=1;return 0;}const unsigned char*p=c->p;c->p+=n;c->n-=n;return p;}
static uint64_t u(C*c,unsigned n){const unsigned char*p=take(c,n);uint64_t v=0;if(p)for(unsigned i=0;i<n;i++)v|=(uint64_t)p[i]<<(8*i);return v;}
static S str(C*c){uint64_t n=u(c,8);if(n>0xffffffffu){c->bad=1;return (S){0};}const unsigned char*p=take(c,n);return (S){p,p?(unsigned)n:0};}
static int eq(S a,const char*b){unsigned i=0;while(i<a.n&&b[i]&&a.p[i]==(unsigned char)b[i])i++;return i==a.n&&!b[i];}
static unsigned width(unsigned t){static const unsigned w[]={1,1,2,2,4,4,4,1,0,0,8,8,8};return t<13?w[t]:0;}
static void skip(C*c,unsigned t){unsigned w=width(t);if(w){take(c,w);return;}if(t==8){str(c);return;}if(t==9){unsigned k=u(c,4);uint64_t n=u(c,8);w=width(k);if(w&&n<=c->n/w){take(c,n*w);return;}if(k==8&&n<=c->n/8){while(n--&&!c->bad)str(c);return;}}c->bad=1;}
static unsigned hash(S a,S b){unsigned h=2166136261u;for(unsigned i=0;i<a.n;i++)h=(h^a.p[i])*16777619u;for(unsigned i=0;i<b.n;i++)h=(h^b.p[i])*16777619u;return h;}
static int same(S x,S a,S b){if(x.n!=(uint64_t)a.n+b.n)return 0;for(unsigned i=0;i<a.n;i++)if(x.p[i]!=a.p[i])return 0;for(unsigned i=0;i<b.n;i++)if(x.p[a.n+i]!=b.p[i])return 0;return 1;}
static unsigned lookup(const S*v,const unsigned*h,unsigned mask,S a,S b){unsigned i=hash(a,b)&mask;while(h[i]){unsigned j=h[i]-1;if(same(v[j],a,b))return j;i=(i+1)&mask;}return ~0u;}
static unsigned le(const unsigned char*p){return p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;}
/* ByteLevel inverse mapping, all Unicode scalars are <= 323. */
static int byte_token(S s,const int16_t*map,unsigned char*out){unsigned n=0;for(unsigned i=0;i<s.n;){unsigned c=s.p[i++];if(c>=0xc2&&c<=0xc5&&i<s.n&&(s.p[i]&192)==128)c=((c&31)<<6)|(s.p[i++]&63);else if(c>=128)return -1;if(c>=324||map[c]<0)return -1;if(out)out[n]=(unsigned char)map[c];n++;}return (int)n;}
static int less(const unsigned*a,const unsigned*b){return a[0]<b[0]||(a[0]==b[0]&&a[1]<b[1]);}
static void swap(unsigned*a,unsigned*b){for(unsigned i=0;i<4;i++){unsigned x=a[i];a[i]=b[i];b[i]=x;}}
static void down(unsigned*a,unsigned n,unsigned i){while(i<n/2){unsigned j=2*i+1;if(j+1<n&&less(a+4*j,a+4*(j+1)))j++;if(!less(a+4*i,a+4*j))break;swap(a+4*i,a+4*j);i=j;}}
static void sort(unsigned*a,unsigned n){for(unsigned i=n/2;i;)down(a,n,--i);while(n>1){swap(a,a+4*(--n));down(a,n,0);}}
static uint64_t pages(uint64_t n){return (n+PMM_PAGE-1)/PMM_PAGE;}
int gguf_tok_open(Tok*t,Pmm*p,const void*data,size_t bytes,unsigned vocab){t->h=0;if(vocab<261||vocab>200000)return 0;C c={data,bytes,0},tokens={0},merges={0},types={0};if(u(&c,4)!=0x46554747||u(&c,4)!=3)return 0;u(&c,8);uint64_t nk=u(&c,8);if(nk>65536)return 0;unsigned nv=0,nm=0,eos=~0u,flags=0;
 for(uint64_t i=0;i<nk&&!c.bad;i++){S k=str(&c);unsigned ty=u(&c,4),bit=0;
  if(eq(k,"tokenizer.ggml.model")){bit=1;if(ty!=8||!eq(str(&c),"gpt2"))return 0;}
  else if(eq(k,"tokenizer.ggml.pre")){bit=2;if(ty!=8||!eq(str(&c),"qwen2"))return 0;}
  else if(eq(k,"tokenizer.ggml.tokens")||eq(k,"tokenizer.ggml.merges")){int v=eq(k,"tokenizer.ggml.tokens");bit=v?4:8;if(ty!=9||u(&c,4)!=8)return 0;uint64_t n=u(&c,8);if(n>(v?200000u:1000000u)||n>c.n/8)return 0;if(v){tokens=c;nv=n;}else{merges=c;nm=n;}while(n--&&!c.bad)str(&c);}
  else if(eq(k,"tokenizer.ggml.token_type")){bit=16;if(ty!=9||u(&c,4)!=5||u(&c,8)!=vocab)return 0;types=c;take(&c,(size_t)vocab*4);}
  else if(eq(k,"tokenizer.ggml.eos_token_id")){bit=32;if(ty!=4)return 0;eos=u(&c,4);}
  else if(eq(k,"tokenizer.ggml.add_bos_token")){if(ty!=7||u(&c,1))return 0;}
  else skip(&c,ty);
  if(bit&flags)return 0;
  flags|=bit;
 }
 if(c.bad||(flags&63)!=63||nv!=vocab||eos>=nv)return 0;
 unsigned slots=1;while(slots<2*nv)slots<<=1;uint64_t sp=pages((uint64_t)nv*sizeof(S)+(uint64_t)slots*4),scratch=pmm_alloc(p,sp),out=0,op=0;if(!scratch)return 0;S*v=(S*)(uintptr_t)scratch;unsigned*h=(unsigned*)(v+nv),mask=slots-1;for(unsigned i=0;i<slots;i++)h[i]=0;
 int16_t map[324];unsigned next=256;for(unsigned i=0;i<324;i++)map[i]=-1;for(unsigned b=0;b<256;b++){unsigned x=(b>=33&&b<=126)||(b>=161&&b<=172)||b>=174?b:next++;map[x]=b;}
 uint64_t total=0;unsigned im=~0u,end=~0u,eot=~0u,think=0,unthink=0;
 for(unsigned i=0;i<nv;i++){v[i]=str(&tokens);unsigned type=le(types.p+4*i);if(tokens.bad||v[i].n>4096||!v[i].n||type<1||type>5)goto fail;unsigned j=hash(v[i],(S){0})&mask;while(h[j]){if(same(v[h[j]-1],v[i],(S){0}))goto fail;j=(j+1)&mask;}h[j]=i+1;
  int n=type==1?byte_token(v[i],map,0):(int)v[i].n;if(n<0)goto fail;total+=(unsigned)n;
  if(type!=1){if(eq(v[i],"<|im_start|>"))im=i;else if(eq(v[i],"<|im_end|>"))end=i;else if(eq(v[i],"<|endoftext|>"))eot=i;else if(eq(v[i],"<think>"))think=1;else if(eq(v[i],"</think>"))unthink=1;}
  else {if(eq(v[i],"<think>"))think=1;else if(eq(v[i],"</think>"))unthink=1;}
 }
 if(im==~0u||end==~0u||eot==~0u||!think||!unthink||(eos!=end&&eos!=eot))goto fail;
 unsigned nr=sizeof unicode_ranges/sizeof *unicode_ranges;total+=32+1024+4ull*(nv+1)+16ull*nm+12ull*nr;if(total>0xffffffffu)goto fail;op=pages(total);out=pmm_alloc(p,op);if(!out)goto fail;
 unsigned*head=(unsigned*)(uintptr_t)out,*bid=head+8,*off=bid+256,*m=off+nv+1,*r=m+4*nm;unsigned char*raw=(unsigned char*)(r+3*nr);head[0]=0x314b5441;head[1]=total;head[2]=nv;head[3]=nm;head[4]=nr;head[5]=im;head[6]=end;head[7]=eot;
 for(unsigned b=0;b<256;b++){unsigned x=0;while(x<324&&map[x]!=(int)b)x++;unsigned char tmp[2];unsigned n;if(x<128){tmp[0]=x;n=1;}else{tmp[0]=0xc0|(x>>6);tmp[1]=0x80|(x&63);n=2;}unsigned id=lookup(v,h,mask,(S){tmp,n},(S){0});if(id==~0u||le(types.p+4*id)!=1)goto fail;bid[b]=id;}
 off[0]=0;for(unsigned i=0;i<nv;i++){unsigned n=v[i].n;if(le(types.p+4*i)==1){int k=byte_token(v[i],map,raw+off[i]);if(k<0)goto fail;n=k;}else for(unsigned j=0;j<n;j++)raw[off[i]+j]=v[i].p[j];off[i+1]=off[i]+n;}
 for(unsigned i=0;i<nm;i++){S s=str(&merges);unsigned j=0;while(j<s.n&&s.p[j]!=' ')j++;if(merges.bad||!j||j+1>=s.n)goto fail;S a={s.p,j},b={s.p+j+1,s.n-j-1};unsigned x=lookup(v,h,mask,a,(S){0}),y=lookup(v,h,mask,b,(S){0}),z=lookup(v,h,mask,a,b);if(x==~0u||y==~0u||z==~0u||le(types.p+4*x)!=1||le(types.p+4*y)!=1||le(types.p+4*z)!=1)goto fail;m[4*i]=x;m[4*i+1]=y;m[4*i+2]=i;m[4*i+3]=z;}
 sort(m,nm);for(unsigned i=0;i<nr;i++){uint64_t x=unicode_ranges[i];r[3*i]=x&0x1fffff;r[3*i+1]=(x>>21)&0x1fffff;r[3*i+2]=x>>42;}
 if(!tok_open(t,head,total))goto fail;
 /* Verify the fixed non-thinking template can actually be encoded. */
 unsigned test[128];if(tok_chat(t,"Hello",test,128)<=0)goto fail;
 pmm_free(p,scratch,sp);return 1;
fail:t->h=0;if(out)pmm_free(p,out,op);pmm_free(p,scratch,sp);return 0;
}
