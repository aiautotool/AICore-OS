#include "gguf_tokenizer.h"
#include "unicode_ranges.h"
/* Bounded metadata reader: Qwen GPT-2 BPE and a SentencePiece score-BPE subset. */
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
/* SentencePiece score-BPE (GGUF model=llama). This is not unigram or a
 * general SentencePiece normalizer. Only the identity/space-marker subset. */
typedef struct {const S*v;const unsigned*h;const unsigned char*scores;unsigned mask,prefix;} Sp;
static float score(const unsigned char*p){union{uint32_t u;float f;}x={le(p)};return x.f;}
static int hex_digit(unsigned c){if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;return -1;}
static int byte_id(S s){if(s.n!=6||s.p[0]!='<'||s.p[1]!='0'||s.p[2]!='x'||s.p[5]!='>')return -1;int a=hex_digit(s.p[3]),b=hex_digit(s.p[4]);return a<0||b<0?-1:16*a+b;}
static int marker(const unsigned char*p,unsigned n){return n>=3&&p[0]==0xe2&&p[1]==0x96&&p[2]==0x81;}
static unsigned utf8len(const unsigned char*p,unsigned n){unsigned c=*p,k=c<128?1:c>=0xc2&&c<=0xdf?2:c>=0xe0&&c<=0xef?3:c>=0xf0&&c<=0xf4?4:0;if(!k||k>n)return 0;for(unsigned j=1;j<k;j++)if((p[j]&192)!=128)return 0;if(k==3&&((c==0xe0&&p[1]<0xa0)||(c==0xed&&p[1]>=0xa0)))return 0;if(k==4&&((c==0xf0&&p[1]<0x90)||(c==0xf4&&p[1]>=0x90)))return 0;return k;}
static int sp_encode(const Tok*t,const char*text,unsigned*out,unsigned cap){const Sp*s=t->extra;unsigned n=0;while(text[n]){if(n==1024)return -1;n++;}if(!n)return 0;
 unsigned char buf[3075];unsigned len=0;unsigned off[1026],count=0;if(s->prefix){buf[len++]=0xe2;buf[len++]=0x96;buf[len++]=0x81;off[count++]=0;}
 for(unsigned i=0;i<n;){unsigned k=utf8len((const unsigned char*)text+i,n-i);if(!k)return -1;off[count++]=len;if(text[i]==' '){buf[len++]=0xe2;buf[len++]=0x96;buf[len++]=0x81;}else for(unsigned j=0;j<k;j++)buf[len++]=(unsigned char)text[i+j];i+=k;}off[count]=len;
 while(count>1){unsigned best=~0u;float bs=-1e10f;for(unsigned i=0;i+1<count;i++){unsigned id=lookup(s->v,s->h,s->mask,(S){buf+off[i],off[i+2]-off[i]},(S){0});if(id!=~0u){float sc=score(s->scores+4*id);if(best==~0u||sc>bs){best=i;bs=sc;}}}if(best==~0u)break;for(unsigned i=best+1;i<count;i++)off[i]=off[i+1];count--;}
 unsigned w=0;for(unsigned i=0;i<count;i++){unsigned id=lookup(s->v,s->h,s->mask,(S){buf+off[i],off[i+1]-off[i]},(S){0});if(id!=~0u){if(w==cap)return -1;out[w++]=id;}else for(unsigned j=off[i];j<off[i+1];j++){if(w==cap)return -1;out[w++]=t->bytes[buf[j]];}}return (int)w;}
static int sp_open(Tok*t,Pmm*p,const void*data,size_t bytes,unsigned nv){C c={data,bytes,0},tokens={0},types={0},scores={0};if(nv<259||nv>262144||u(&c,4)!=0x46554747||u(&c,4)!=3)return 0;u(&c,8);uint64_t nk=u(&c,8);if(nk>65536)return 0;unsigned bos=~0u,eos=~0u,prefix=1,flags=0,template=0;
 for(uint64_t i=0;i<nk&&!c.bad;i++){S k=str(&c);unsigned ty=u(&c,4),bit=0;
 if(eq(k,"tokenizer.ggml.model")){bit=1;if(ty!=8||!eq(str(&c),"llama"))return 0;}
 else if(eq(k,"tokenizer.ggml.tokens")){bit=2;if(ty!=9||u(&c,4)!=8||u(&c,8)!=nv)return 0;tokens=c;for(unsigned j=0;j<nv&&!c.bad;j++)str(&c);}
 else if(eq(k,"tokenizer.ggml.token_type")||eq(k,"tokenizer.ggml.scores")){int a=eq(k,"tokenizer.ggml.token_type");bit=a?4:8;if(ty!=9||u(&c,4)!=(a?5u:6u)||u(&c,8)!=nv)return 0;if(a)types=c;else scores=c;take(&c,(size_t)nv*4);}
 else if(eq(k,"tokenizer.ggml.bos_token_id")||eq(k,"tokenizer.ggml.eos_token_id")){int a=eq(k,"tokenizer.ggml.bos_token_id");bit=a?16:32;if(ty!=4)return 0;unsigned id=u(&c,4);if(a)bos=id;else eos=id;}
 else if(eq(k,"tokenizer.ggml.add_space_prefix")){bit=64;if(ty!=7||(prefix=u(&c,1))>1)return 0;}
 else if(eq(k,"tokenizer.ggml.remove_extra_whitespaces")){bit=128;if(ty!=7||u(&c,1))return 0;}
 else if(eq(k,"tokenizer.ggml.precompiled_charsmap")){if(ty!=9||u(&c,4)!=0||u(&c,8))return 0;}
 else if(eq(k,"tokenizer.chat_template")){bit=256;if(ty!=8)return 0;template=str(&c).n!=0;}
 else skip(&c,ty);
 if(bit&flags)return 0;
 flags|=bit;}
 if(c.bad||(flags&63)!=63||bos>=nv||eos>=nv||bos==eos)return 0;
 unsigned slots=1;while(slots<2*nv)slots<<=1;uint64_t total=32+sizeof(Sp)+(uint64_t)nv*sizeof(S)+(uint64_t)(slots+256+nv+1)*4;C tmp=tokens;
 for(unsigned i=0;i<nv;i++){S a=str(&tmp);if(tmp.bad||!a.n||a.n>4096)return 0;total+=a.n;}if(total>0xffffffffu)return 0;
 uint64_t np=pages(total),addr=pmm_alloc(p,np);if(!addr)return 0;unsigned*head=(void*)(uintptr_t)addr;Sp*sp=(void*)(head+8);S*v=(void*)(sp+1);unsigned*h=(void*)(v+nv),*bid=h+slots,*off=bid+256;unsigned char*raw=(void*)(off+nv+1);unsigned mask=slots-1;
 for(unsigned i=0;i<slots;i++)h[i]=0;
 for(unsigned i=0;i<256;i++)bid[i]=~0u;
 off[0]=0;
 for(unsigned i=0;i<nv;i++){v[i]=str(&tokens);unsigned ty=le(types.p+4*i),w=off[i];float sc=score(scores.p+4*i);if(tokens.bad||ty<1||ty>6||!(sc>=-1e9f&&sc<=1e9f))goto fail;
 if(ty==1){unsigned j=hash(v[i],(S){0})&mask;while(h[j]){if(same(v[h[j]-1],v[i],(S){0}))goto fail;j=(j+1)&mask;}h[j]=i+1;}
 if(ty==6){int b=byte_id(v[i]);if(b<0||bid[b]!=~0u)goto fail;bid[b]=i;raw[w++]=b;}
 else {for(unsigned j=0;j<v[i].n;){if(marker(v[i].p+j,v[i].n-j)){raw[w++]=' ';j+=3;}else raw[w++]=v[i].p[j++];}}off[i+1]=w;}
 for(unsigned i=0;i<256;i++)if(bid[i]==~0u)goto fail;
 *sp=(Sp){v,h,scores.p,mask,prefix};head[0]=0x314d5053;head[1]=total;head[2]=nv;head[3]=head[4]=0;head[5]=bos;head[6]=head[7]=eos;
 *t=(Tok){.h=head,.bytes=bid,.offset=off,.data=raw,.size=total,.kind=2,.template_present=template,.extra=sp,.types=types.p,.encode=sp_encode};return 1;
 fail:pmm_free(p,addr,np);return 0;}
int gguf_tok_open(Tok*t,Pmm*p,const void*data,size_t bytes,unsigned vocab){*t=(Tok){0};if(vocab<259||vocab>262144)return 0;C c={data,bytes,0},tokens={0},merges={0},types={0};if(u(&c,4)!=0x46554747||u(&c,4)!=3)return 0;u(&c,8);uint64_t nk=u(&c,8);if(nk>65536)return 0;C scan=c;for(uint64_t i=0;i<nk&&!scan.bad;i++){S key=str(&scan);unsigned ty=u(&scan,4);if(eq(key,"tokenizer.ggml.model")){if(ty!=8)return 0;S m=str(&scan);if(eq(m,"llama"))return sp_open(t,p,data,bytes,vocab);break;}skip(&scan,ty);}
 unsigned nv=0,nm=0,eos=~0u,flags=0,template=0;
 for(uint64_t i=0;i<nk&&!c.bad;i++){S k=str(&c);unsigned ty=u(&c,4),bit=0;
  if(eq(k,"tokenizer.ggml.model")){bit=1;if(ty!=8)return 0;S model=str(&c);if(eq(model,"llama"))return sp_open(t,p,data,bytes,vocab);if(!eq(model,"gpt2")||vocab>200000)return 0;}
  else if(eq(k,"tokenizer.ggml.pre")){bit=2;if(ty!=8||!eq(str(&c),"qwen2"))return 0;}
  else if(eq(k,"tokenizer.ggml.tokens")||eq(k,"tokenizer.ggml.merges")){int v=eq(k,"tokenizer.ggml.tokens");bit=v?4:8;if(ty!=9||u(&c,4)!=8)return 0;uint64_t n=u(&c,8);if(n>(v?200000u:1000000u)||n>c.n/8)return 0;if(v){tokens=c;nv=n;}else{merges=c;nm=n;}while(n--&&!c.bad)str(&c);}
  else if(eq(k,"tokenizer.ggml.token_type")){bit=16;if(ty!=9||u(&c,4)!=5||u(&c,8)!=vocab)return 0;types=c;take(&c,(size_t)vocab*4);}
  else if(eq(k,"tokenizer.ggml.eos_token_id")){bit=32;if(ty!=4)return 0;eos=u(&c,4);}
  else if(eq(k,"tokenizer.ggml.add_bos_token")){if(ty!=7||u(&c,1))return 0;}
  else if(eq(k,"tokenizer.chat_template")){bit=64;if(ty!=8)return 0;template=str(&c).n!=0;}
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
 t->template_present=template;
 /* Verify the fixed non-thinking template can actually be encoded. */
 unsigned test[128];if(tok_chat(t,"Hello",test,128)<=0)goto fail;
 pmm_free(p,scratch,sp);return 1;
fail:t->h=0;if(out)pmm_free(p,out,op);pmm_free(p,scratch,sp);return 0;
}
