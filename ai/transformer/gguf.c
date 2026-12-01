#include "gguf.h"
#include "q8.h"
#include "cpu.h"
/* Bounded cursor; never dereference an unaligned on-disk scalar. */
typedef struct {const unsigned char *p;size_t n;int bad;} Cur;
typedef struct {const unsigned char*p;size_t n;} Str;
static const unsigned char *take(Cur*c,size_t n){if(c->bad||n>c->n){c->bad=1;return 0;}const unsigned char*p=c->p;c->p+=n;c->n-=n;return p;}
static uint64_t u(Cur*c,unsigned n){const unsigned char*p=take(c,n);uint64_t a=0;if(p)for(unsigned i=0;i<n;i++)a|=(uint64_t)p[i]<<(8*i);return a;}
static Str str(Cur*c){uint64_t n=u(c,8);const unsigned char*p=take(c,n);return (Str){p,p?(size_t)n:0};}
static int eq(Str a,const char*b){size_t i=0;while(b[i]&&i<a.n&&a.p[i]==(unsigned char)b[i])i++;return i==a.n&&!b[i];}
static int pref(Str a,const char*b,Str*out){size_t i=0;while(b[i]&&i<a.n&&a.p[i]==(unsigned char)b[i])i++;if(b[i])return 0;*out=(Str){a.p+i,a.n-i};return 1;}
static unsigned width(unsigned t){static const unsigned sizes[]={1,1,2,2,4,4,4,1,0,0,8,8,8};return t<13?sizes[t]:0;}
static void skip(Cur*c,unsigned t){unsigned w=width(t);if(w){take(c,w);return;}if(t==8){str(c);return;}if(t==9){unsigned k=u(c,4);uint64_t n=u(c,8);w=width(k);if(w){if(n>c->n/w){c->bad=1;return;}take(c,n*w);}else if(k==8&&n<=c->n/8){while(n--&&!c->bad)str(c);}else c->bad=1;return;}c->bad=1;}
static float f32(uint32_t v){union{uint32_t u;float f;}x={v};return x.f;}
static unsigned bsize(unsigned t){switch(t){case 0:return 4;case 1:return 2;case 8:return 34;case 12:return 144;case 13:return 176;case 14:return 210;default:return 0;}}
static unsigned block(unsigned t){return t==0||t==1?1:t==8?32:256;}
static uint16_t le16(const unsigned char*p){return p[0]|(uint16_t)p[1]<<8;}
static uint32_t le32(const unsigned char*p){return le16(p)|(uint32_t)le16(p+2)<<16;}
static float half(const unsigned char*p){return half_float(le16(p));}
/* GGML K-block layout: eight 32-element subgroups, packed 6-bit scales/minima. */
int gguf_decode(unsigned t,const unsigned char*p,float*y){if(t==0){*y=f32(le32(p));return 1;}if(t==1){*y=half(p);return 1;}if(t==8){float d=half(p);for(unsigned i=0;i<32;i++)y[i]=d*(int8_t)p[2+i];return 1;}
 if(t==12||t==13){float d=half(p),m=half(p+2);const unsigned char*s=p+4,*h=p+16,*q=t==12?h:h+32;for(unsigned j=0;j<8;j++){unsigned sc=j<4?s[j]&63:(s[j+4]&15)|((s[j-4]>>6)<<4),mn=j<4?s[j+4]&63:(s[j+4]>>4)|((s[j]>>6)<<4);for(unsigned i=0;i<32;i++){unsigned a=q[(j/2)*32+i],v=(a>>(4*(j&1)))&15;if(t==13)v|=((h[i]>>j)&1)<<4;y[j*32+i]=d*sc*v-m*mn;}}return 1;}
 if(t==14){float d=half(p+208);for(unsigned g=0;g<2;g++)for(unsigned i=0;i<32;i++)for(unsigned j=0;j<4;j++){unsigned a=p[g*64+i+(j&1)*32],hi=p[128+g*32+i];int v=(int)(((a>>(4*(j>>1)))&15)|(((hi>>(2*j))&3)<<4))-32;unsigned k=g*128+j*32+i;y[k]=d*(int8_t)p[192+k/16]*v;}return 1;}return 0;}
int gguf_row(const GgTensor*t,unsigned r,float*y){if(!t->data||r>=t->rows)return 0;unsigned b=block(t->type),s=bsize(t->type);const unsigned char*p=t->data+r*t->stride;for(unsigned i=0;i<t->cols;i+=b,p+=s)if(!gguf_decode(t->type,p,y+i))return 0;return 1;}
void gguf_matvec(const GgTensor*t,const float*x,float*y){unsigned b=block(t->type),s=bsize(t->type);float tmp[256];for(unsigned r=0;r<t->rows;r++){const unsigned char*p=t->data+r*t->stride;float sum=0;for(unsigned i=0;i<t->cols;i+=b,p+=s){gguf_decode(t->type,p,tmp);for(unsigned j=0;j<b;j++)sum+=tmp[j]*x[i+j];}y[r]=sum;}}
/* Experimental per-32 Q8_0 activation dot, not the GGML Q8_K layout.
   Q4_K's asymmetric minimum requires the sum of activation values. */
int gguf_q4k_q8_matvec(const GgTensor*t,const Q8*x,float*y,Dot32 dot){
 if(!t||!x||!y||!dot||!t->data||t->type!=12||!t->cols||t->cols%256||t->stride<(size_t)(t->cols/256)*144)return 0;
 for(unsigned r=0;r<t->rows;r++){
  const unsigned char*p=t->data+(size_t)r*t->stride;float sum=0;
  for(unsigned k=0;k<t->cols;k+=256,p+=144){
   float d=half(p),m=half(p+2);const unsigned char*scales=p+4,*q=p+16;
   for(unsigned j=0;j<8;j++){
    unsigned sc=j<4?scales[j]&63:(scales[j+4]&15)|((scales[j-4]>>6)<<4);
    unsigned mn=j<4?scales[j+4]&63:(scales[j+4]>>4)|((scales[j]>>6)<<4);
    int8_t unpacked[32];int32_t sx=0;const Q8*a=&x[k/32+j];
    for(unsigned i=0;i<32;i++){unpacked[i]=(int8_t)((q[(j/2)*32+i]>>(4*(j&1)))&15);sx+=a->v[i];}
    sum+=half_float(a->scale)*(d*sc*dot(unpacked,a->v)-m*mn*sx);
   }
  }
  y[r]=sum;
 }
 return 1;
}
/* Experimental block-256 Q8K variant. Per-16 activation sums are prepared
   once, so the asymmetric Q4_K correction needs no per-row activation scan. */
int gguf_q4k_q8k_matvec(const GgTensor*t,const Q8K*x,float*y,Dot32 dot){
 if(!t||!x||!y||!dot||!t->data||t->type!=12||!t->cols||t->cols%256||t->stride<(size_t)(t->cols/256)*144)return 0;
 for(unsigned r=0;r<t->rows;r++){
  const unsigned char*p=t->data+(size_t)r*t->stride;float sum=0;
  for(unsigned k=0;k<t->cols;k+=256,p+=144){
   float d=half(p),m=half(p+2);const unsigned char*scales=p+4,*q=p+16;const Q8K*a=&x[k/256];
   for(unsigned j=0;j<8;j++){
    unsigned sc=j<4?scales[j]&63:(scales[j+4]&15)|((scales[j-4]>>6)<<4);
    unsigned mn=j<4?scales[j+4]&63:(scales[j+4]>>4)|((scales[j]>>6)<<4);
    int8_t unpacked[32];for(unsigned i=0;i<32;i++)unpacked[i]=(int8_t)((q[(j/2)*32+i]>>(4*(j&1)))&15);
    int32_t sx=(int32_t)a->sums[2*j]+a->sums[2*j+1];
    sum+=a->scale*(d*sc*dot(unpacked,a->v+j*32)-m*mn*sx);
   }
  }
  y[r]=sum;
 }
 return 1;
}
/* Packed K-quant float activation kernels; weights stay compressed. */
#define KERNEL(NAME,L,ATTR) \
ATTR static void NAME(const GgTensor*t,const float*x,float*y){ \
 typedef unsigned char B __attribute__((vector_size(L))); \
 typedef unsigned int U __attribute__((vector_size(4*L))); \
 typedef int I __attribute__((vector_size(4*L))); \
 typedef float F __attribute__((vector_size(4*L))); \
 unsigned sz=bsize(t->type); \
 for(unsigned r=0;r<t->rows;r++){F acc={0};const unsigned char*p=t->data+r*t->stride; \
 for(unsigned k=0;k<t->cols;k+=256,p+=sz){ \
 if(t->type==12||t->type==13){float d=half(p),m=half(p+2);const unsigned char*s=p+4,*h=p+16,*q=t->type==12?h:h+32; \
 for(unsigned j=0;j<8;j++){unsigned sc=j<4?s[j]&63:(s[j+4]&15)|((s[j-4]>>6)<<4),mn=j<4?s[j+4]&63:(s[j+4]>>4)|((s[j]>>6)<<4); \
 for(unsigned i=0;i<32;i+=L){B qb,hb;F a;__builtin_memcpy(&qb,q+(j/2)*32+i,L);U v=(__builtin_convertvector(qb,U)>>(4*(j&1)))&15u; \
 if(t->type==13){__builtin_memcpy(&hb,h+i,L);v|=((__builtin_convertvector(hb,U)>>j)&1u)<<4;} \
 __builtin_memcpy(&a,x+k+j*32+i,4*L);F w=__builtin_convertvector(v,F)*(d*sc)-m*mn;acc+=w*a;}} \
 }else{float d=half(p+208);for(unsigned g=0;g<2;g++)for(unsigned j=0;j<4;j++)for(unsigned i=0;i<32;i+=L){B lo,hi;F a; \
 __builtin_memcpy(&lo,p+g*64+i+(j&1)*32,L);__builtin_memcpy(&hi,p+128+g*32+i,L); \
 U v=((__builtin_convertvector(lo,U)>>(4*(j>>1)))&15u)|(((__builtin_convertvector(hi,U)>>(2*j))&3u)<<4); \
 unsigned o=g*128+j*32+i;__builtin_memcpy(&a,x+k+o,4*L);F w=__builtin_convertvector(__builtin_convertvector(v,I)-32,F)*(d*(int8_t)p[192+o/16]);acc+=w*a;}}} \
 float sum=0;for(unsigned j=0;j<L;j++)sum+=acc[j];y[r]=sum;}}
#ifdef __aarch64__
KERNEL(k_neon,4,)
#else
KERNEL(k_avx2,8,__attribute__((target("avx2"))))
KERNEL(k_avx512,16,__attribute__((target("avx512f,avx512bw"))))
static int k512_ready(void){unsigned a,b,c,d;cpuid(7,0,&a,&b,&c,&d);if((b&((1u<<16)|(1u<<30)))!=((1u<<16)|(1u<<30)))return 0;__asm__ volatile("xgetbv":"=a"(a),"=d"(d):"c"(0u));return (a&0xe6)==0xe6;}
#endif
const char *gguf_k_backend(Dot32 dot){
#ifdef __aarch64__
 return dot==dot_arm_neon||dot==dot_arm_dp?"NEON":"scalar";
#else
 return dot==dot_avx2||dot==dot_vnni?(k512_ready()?"AVX-512":"AVX2"):"scalar";
#endif
}
static void gguf_matvec_local(const GgTensor*t,const float*x,float*y,Dot32 dot){if(t->type>=12&&t->type<=14){
#ifdef __aarch64__
 if(dot==dot_arm_neon||dot==dot_arm_dp){k_neon(t,x,y);return;}
#else
 if(dot==dot_avx2||dot==dot_vnni){if(k512_ready())k_avx512(t,x,y);else k_avx2(t,x,y);return;}
#endif
 }gguf_matvec(t,x,y);}
static GgParallel gguf_parallel;
void gguf_set_parallel(GgParallel fn){gguf_parallel=fn;}
typedef struct {const GgTensor*t;const float*x;float*y;Dot32 dot;} GgJob;
static void gguf_slice(void*v,size_t a,size_t b){GgJob*j=v;GgTensor part=*j->t;part.data+=a*part.stride;part.rows=(unsigned)(b-a);gguf_matvec_local(&part,j->x,j->y+a,j->dot);}
void gguf_matvec_dispatch(const GgTensor*t,const float*x,float*y,Dot32 dot){
 if(gguf_parallel&&t->rows>=64&&(uint64_t)t->rows*t->cols>=65536){GgJob j={t,x,y,dot};gguf_parallel(t->rows,gguf_slice,&j);}
 else gguf_matvec_local(t,x,y,dot);
}
/* Submit projections sharing an activation as one worker job. Rows retain
   their original order and kernel, including Q8 activation quantization. */
typedef struct {const GgTensor *const *t;const float *x;const Q8 *quant;float *const *y;unsigned count;Dot32 dot;} GgGroup;
static void gguf_group_slice(void *v,size_t begin,size_t end){
 GgGroup *j=v;size_t base=0;
 for(unsigned i=0;i<j->count;i++){
  const GgTensor *t=j->t[i];size_t limit=base+t->rows;
  if(begin<limit&&end>base){size_t a=begin>base?begin-base:0,b=end<limit?end-base:t->rows;
   if(t->type==8)q8_matvec_local((const Q8*)t->data+a*(t->cols/32),j->quant,j->y[i]+a,b-a,t->cols,j->dot);
   else {GgTensor part=*t;part.data+=a*t->stride;part.rows=(unsigned)(b-a);gguf_matvec_local(&part,j->x,j->y[i]+a,j->dot);}
  }
  base=limit;
 }
}
void gguf_matvec_group(const GgTensor *const *t,const float*x,const Q8*quant,float *const*y,unsigned count,Dot32 dot){
 size_t rows=0;uint64_t work=0;for(unsigned i=0;i<count;i++){rows+=t[i]->rows;work+=(uint64_t)t[i]->rows*t[i]->cols;}
 GgGroup job={t,x,quant,y,count,dot};
 if(gguf_parallel&&work>=65536&&rows>=64)gguf_parallel(rows,gguf_group_slice,&job);
 else gguf_group_slice(&job,0,rows);
}
#ifdef AICORE_TEST_K
int gguf_test_k(const GgTensor*t,const float*x,float*y,unsigned mode){
#ifdef __aarch64__
 if(mode==1){k_neon(t,x,y);return 1;}
#else
 if(mode==1&&__builtin_cpu_supports("avx2")){k_avx2(t,x,y);return 1;}
 if(mode==2&&__builtin_cpu_supports("avx2")&&k512_ready()){k_avx512(t,x,y);return 1;}
#endif
 return 0;}
#endif
#undef KERNEL
static float root(float x){float y;
#ifdef __aarch64__
__asm__("fsqrt %s0,%s1":"=w"(y):"w"(x));
#else
__asm__("sqrtss %1,%0":"=x"(y):"x"(x));
#endif
return y;}
static int tensor(Cur*c,Str*name,GgTensor*t,uint64_t*off){*name=str(c);unsigned nd=u(c,4);if(nd<1||nd>2||!name->n)return 0;uint64_t col=u(c,8),row=nd==2?u(c,8):1;unsigned type=u(c,4),sz=bsize(type),b=block(type);*off=u(c,8);if(c->bad||!col||col>262144||!row||row>262144||!sz||col%b)return 0;*t=(GgTensor){0,type,col,row,(size_t)(col/b)*sz};return 1;}
static int assign(GgTensor*dst,GgTensor t,unsigned col,unsigned row){if(dst->data||t.cols!=col||t.rows!=row)return 0;*dst=t;return 1;}
static int norm(const float**dst,GgTensor t,unsigned n){if(*dst||t.type!=0||t.cols!=n||t.rows!=1||((uintptr_t)t.data&3))return 0;*dst=(const float*)t.data;return 1;}
int gguf_open(GgModel*m,const void*data,size_t bytes){Cur c={data,bytes,0};*m=(GgModel){0};if(u(&c,4)!=0x46554747||u(&c,4)!=3)return 0;uint64_t nt=u(&c,8),nk=u(&c,8);if(!nt||nt>1024||nk>65536)return 0;unsigned align=32,seen=0;Str arch={0};Cur meta=c;
 for(uint64_t i=0;i<nk&&!c.bad;i++){Str k=str(&c);unsigned t=u(&c,4);if(eq(k,"general.name")&&t==8){Str n=str(&c);size_t z=n.n<sizeof(m->name)-1?n.n:sizeof(m->name)-1;for(size_t j=0;j<z;j++){unsigned char ch=n.p[j];m->name[j]=(ch>=32&&ch<127)?(char)ch:'?' ;}m->name[z]=0;}else if(eq(k,"general.architecture")){if(t!=8||arch.p)return 0;arch=str(&c);}else if(eq(k,"general.alignment")){if(t!=4||seen++)return 0;align=u(&c,4);}else if(eq(k,"split.count")){if(t!=2||u(&c,2)!=1)return 0;}else if(eq(k,"general.type")){if(t!=8||!eq(str(&c),"model"))return 0;}else skip(&c,t);}if(c.bad||align<4||align>4096||(align&(align-1)))return 0;const char*prefix;if(eq(arch,"qwen3")){m->arch=1;prefix="qwen3.";}else if(eq(arch,"llama")){m->arch=2;prefix="llama.";}else if(eq(arch,"gemma")){m->arch=3;prefix="gemma.";}else return 0;
 Cur table=c;c=meta;m->theta=10000;m->eps=1e-5f;unsigned keylen=0,vallen=0,rope_dim=0;uint32_t flags=0;
 for(uint64_t i=0;i<nk&&!c.bad;i++){Str k=str(&c),s;unsigned t=u(&c,4);if(!pref(k,prefix,&s)){skip(&c,t);continue;}unsigned *dst=0,bit=0;
#define FIELD(name,field,b) if(eq(s,name)){dst=&(field);bit=1u<<b;}
 FIELD("embedding_length",m->dim,0)else FIELD("feed_forward_length",m->ff,1)else FIELD("attention.head_count",m->heads,2)else FIELD("attention.head_count_kv",m->kv,3)else FIELD("block_count",m->layers,4)else FIELD("context_length",m->context,5)else FIELD("attention.key_length",keylen,6)else FIELD("attention.value_length",vallen,7)else FIELD("rope.dimension_count",rope_dim,8)else FIELD("attention.sliding_window",m->window,11)
#undef FIELD
 if(dst){if(t!=4||flags&bit)return 0;flags|=bit;*dst=u(&c,4);}else if(eq(s,"attention.layer_norm_rms_epsilon")||eq(s,"rope.freq_base")){bit=eq(s,"rope.freq_base")?512:1024;if(t!=6||flags&bit)return 0;flags|=bit;float v=f32(u(&c,4));if(bit==512)m->theta=v;else m->eps=v;}else if(eq(s,"rope.scaling.type")){if(t!=8||!eq(str(&c),"none"))return 0;}else if(eq(s,"expert_count")||eq(s,"expert_used_count")){if(t!=4||u(&c,4))return 0;}else if(eq(s,"attention.causal")){if(t!=7||u(&c,1)!=1)return 0;}else if(pref(s,"rope.scaling.",&k)||eq(s,"attention.logit_softcapping")||eq(s,"final_logit_softcapping")||eq(s,"attention.scale")||eq(s,"embedding_scale")||eq(s,"residual_scale"))return 0;else skip(&c,t);}
 if(c.bad||(flags&55)!=55||!m->dim||m->dim>8192||m->dim%32||!m->ff||m->ff>32768||m->ff%32||!m->heads||m->heads>128||!m->layers||m->layers>64||!m->context||!(m->theta>=1&&m->theta<=1e8f)||!(m->eps>0&&m->eps<.01f))return 0;
 if(m->window&&m->arch!=2)return 0;
 if(!(flags&8))m->kv=m->heads;
 if(!m->kv||m->heads%m->kv)return 0;
 if(!keylen&&m->dim%m->heads)return 0;
 m->hd=keylen?keylen:m->dim/m->heads;if(m->hd<2||m->hd>256||(m->hd&(m->hd-1))||(vallen&&vallen!=m->hd)||(rope_dim&&rope_dim!=m->hd)||m->heads*m->hd%32)return 0;
 c=table;for(uint64_t i=0;i<nt;i++){Str n;GgTensor t;uint64_t o;if(!tensor(&c,&n,&t,&o))return 0;}size_t start=bytes-c.n;if(start>SIZE_MAX-(align-1))return 0;start=(start+align-1)&~(size_t)(align-1);if(start>bytes)return 0;const unsigned char*base=(const unsigned char*)data+start;size_t avail=bytes-start;
 /* Validate nonoverlapping tensor ranges regardless of descriptor ordering. */
 c=table;for(uint64_t i=0;i<nt;i++){Str n;GgTensor t;uint64_t o;if(!tensor(&c,&n,&t,&o)||o%align||o>avail||t.stride>(avail-o)/t.rows)return 0;uint64_t end=o+t.stride*t.rows;Cur other=table;for(uint64_t j=0;j<i;j++){Str nn;GgTensor tt;uint64_t oo;if(!tensor(&other,&nn,&tt,&oo)||oo>avail||tt.stride>(avail-oo)/tt.rows)return 0;if(o<oo+tt.stride*tt.rows&&oo<end)return 0;}t.data=base+o;
 if(eq(n,"token_embd.weight")){if(m->emb.data||t.cols!=m->dim)return 0;m->emb=t;m->vocab=t.rows;}else if(eq(n,"output.weight")){if(m->out.data||t.cols!=m->dim)return 0;m->out=t;}else if(eq(n,"output_norm.weight")){if(!norm(&m->norm,t,m->dim))return 0;}else{Str s;if(!pref(n,"blk.",&s)||!s.n)return 0;unsigned l=0,j=0;while(j<s.n&&s.p[j]>='0'&&s.p[j]<='9'){if(l>64)return 0;l=l*10+s.p[j++]-'0';}if(!j||j>=s.n||s.p[j++]!='.'||l>=m->layers)return 0;s=(Str){s.p+j,s.n-j};GgLayer*a=&m->l[l];unsigned q=m->heads*m->hd,k=m->kv*m->hd;int ok=0;
#define N(name,field,num) if(eq(s,name))ok=norm(&a->field,t,num)
#define M(name,field,col,row) if(eq(s,name))ok=assign(&a->field,t,col,row)
 N("attn_norm.weight",an,m->dim);else N("ffn_norm.weight",fn,m->dim);else N("attn_q_norm.weight",qn,m->hd);else N("attn_k_norm.weight",kn,m->hd);else M("attn_q.weight",q,m->dim,q);else M("attn_k.weight",k,m->dim,k);else M("attn_v.weight",v,m->dim,k);else M("attn_output.weight",o,q,m->dim);else M("ffn_gate.weight",gate,m->dim,m->ff);else M("ffn_up.weight",up,m->dim,m->ff);else M("ffn_down.weight",down,m->ff,m->dim);
#undef N
#undef M
 if(!ok)return 0;}}
 if(!m->emb.data||!m->norm||!m->vocab)return 0;
 if(!m->out.data)m->out=m->emb;
 if(m->out.rows!=m->vocab)return 0;
 for(unsigned i=0;i<m->layers;i++){GgLayer*a=&m->l[i];if(!a->an||!a->fn||!a->q.data||!a->k.data||!a->v.data||!a->o.data||!a->gate.data||!a->up.data||!a->down.data||(m->arch==1?(!a->qn||!a->kn):(a->qn||a->kn)))return 0;}
 float step=m->theta;for(unsigned n=m->hd/2;n>1;n>>=1)step=root(step);float f=1;for(unsigned i=0;i<m->hd/2;i++){m->rope[i]=f;f/=step;}return 1;}
