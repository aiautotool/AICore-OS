#include "qwen.h"
#ifdef __aarch64__
#include "arm64/math.h"
#endif
/* No libc or OS services. The caller supplies model storage and workspace. */
static const unsigned char* take(const unsigned char **p,size_t *left,size_t bytes){if(bytes>*left)return 0;const unsigned char *r=*p;*p+=bytes;*left-=bytes;return r;}
static float sqroot(float x){float r;
#ifdef __aarch64__
__asm__("fsqrt %s0,%s1":"=w"(r):"w"(x));
#else
__asm__("sqrtss %1,%0":"=x"(r):"x"(x));
#endif
return r;}
static float ex(float x){if(x< -80)return 0;if(x>0)return 1/ex(-x);unsigned n=0;while(x<-.5f){x*=.5f;n++;}float a=1+x*(1+x*(.5f+x*(.166666667f+x*(.041666667f+x*(.008333333f+x*.001388889f)))));while(n--)a*=a;return a;}
static void rms(float *y,const float*x,const float*w,unsigned n){float v=0;for(unsigned i=0;i<n;i++)v+=x[i]*x[i];float d=1/sqroot(v/n+1e-6f);for(unsigned i=0;i<n;i++)y[i]=x[i]*d*w[i];}
/* RoPE angles depend only on position, not layer or head. Compute once. */
static void rope_angles(const float*f,unsigned hd,unsigned pos,float*cs,float*sn){for(unsigned i=0;i<hd/2;i++){double a=(double)f[i]*pos;double c,s;
#ifdef __aarch64__
arm_sincos(a,&c,&s);
#else
__asm__("fsincos":"=t"(c),"=u"(s):"0"(a));
#endif
cs[i]=(float)c;sn[i]=(float)s;}}
static void rope(float*x,const float*cs,const float*sn,unsigned hd){for(unsigned i=0;i<hd/2;i++){float x0=x[i],x1=x[i+hd/2];x[i]=x0*cs[i]-x1*sn[i];x[i+hd/2]=x1*cs[i]+x0*sn[i];}}
int qw_open(QWModel*m,const void*data,size_t len){const unsigned char*p=data;if(len<32||((uintptr_t)data&3))return 0;const uint32_t*h=(const uint32_t*)take(&p,&len,32);if(h[0]!=0x31575141)return 0;QWConfig c={h[1],h[2],h[3],h[4],h[5],h[6],h[7]};if(!c.dim||c.dim>8192||c.dim%32||!c.ff||c.ff>32768||c.ff%32||!c.heads||c.heads>128||!c.kv||c.heads%c.kv||!c.hd||c.hd>256||c.hd%2||((c.heads*c.hd)%32)||!c.layers||c.layers>QW_MAX_LAYERS||!c.vocab||c.vocab>262144)return 0;m->c=c;unsigned q=c.heads*c.hd,k=c.kv*c.hd;
/* Pad every tensor to a 4-byte boundary for aligned float arrays. */
#define GET(dst,T,n) do{size_t bytes=(size_t)(n)*sizeof(T);dst=(const T*)take(&p,&len,(bytes+3)&~(size_t)3);if(!(dst))return 0;}while(0)
#define MAT(dst,r,col) GET(dst,Q8,(size_t)(r)*(col)/32)
GET(m->rope,float,c.hd/2);MAT(m->emb,c.vocab,c.dim);GET(m->norm,float,c.dim);
for(unsigned i=0;i<c.layers;i++){QWLayer*l=&m->l[i];GET(l->an,float,c.dim);GET(l->fn,float,c.dim);GET(l->qn,float,c.hd);GET(l->kn,float,c.hd);MAT(l->q,q,c.dim);MAT(l->k,k,c.dim);MAT(l->v,k,c.dim);MAT(l->o,c.dim,q);MAT(l->gate,c.ff,c.dim);MAT(l->up,c.ff,c.dim);MAT(l->down,c.dim,c.ff);}
#undef MAT
#undef GET
return len==0;}
size_t qw_workspace(const QWModel*m,unsigned cap){if(!cap||cap>32768)return 0;QWConfig c=m->c;size_t q=c.heads*c.hd,k=c.kv*c.hd, max=c.ff>c.dim?c.ff:c.dim;if(q>max)max=q;size_t count=3*(size_t)c.dim+2*q+2*k+2*(size_t)c.ff+cap+2*(size_t)c.layers*cap*k;return count*sizeof(float)+max/32*sizeof(Q8);}
int qw_init(QWState*s,const QWModel*m,unsigned cap,void*work,size_t len,Dot32 dot){size_t req=qw_workspace(m,cap);if(!req||req>len||!dot||((uintptr_t)work&3))return 0;QWConfig c=m->c;size_t q=c.heads*c.hd,k=c.kv*c.hd;float *p=work;s->m=m;s->pos=0;s->cap=cap;s->dot=dot;
#define ALLOC(a,n) s->a=p;p+=(n)
ALLOC(x,c.dim);ALLOC(n,c.dim);ALLOC(tmp,c.dim);ALLOC(q,q);ALLOC(att,q);ALLOC(k,k);ALLOC(v,k);ALLOC(gate,c.ff);ALLOC(up,c.ff);ALLOC(score,cap);ALLOC(keys,(size_t)c.layers*cap*k);ALLOC(vals,(size_t)c.layers*cap*k);
#undef ALLOC
s->quant=(Q8*)p;return 1;}
static void quant(QWState*s,const float*x,unsigned n){q8_quantize(x,s->quant,n);}
static void mv(QWState*s,const Q8*w,float*y,unsigned r,unsigned n){q8_matvec(w,s->quant,y,r,n,s->dot);}
int qw_step(QWState*s,unsigned token,float*logits){const QWModel*m=s->m;QWConfig c=m->c;if(token>=c.vocab||s->pos>=s->cap)return 0;unsigned pos=s->pos,hd=c.hd,q=c.heads*hd,k=c.kv*hd;float cs[128],sn[128];rope_angles(m->rope,hd,pos,cs,sn);const Q8*emb=m->emb+(size_t)token*c.dim/32;for(unsigned i=0;i<c.dim/32;i++){float scale=half_float(emb[i].scale);for(unsigned j=0;j<32;j++)s->x[i*32+j]=scale*emb[i].v[j];}
for(unsigned i=0;i<c.layers;i++){const QWLayer*l=&m->l[i];rms(s->n,s->x,l->an,c.dim);quant(s,s->n,c.dim);mv(s,l->q,s->q,q,c.dim);mv(s,l->k,s->k,k,c.dim);mv(s,l->v,s->v,k,c.dim);
for(unsigned h=0;h<c.heads;h++){float*p=s->q+h*hd;rms(p,p,l->qn,hd);rope(p,cs,sn,hd);}for(unsigned h=0;h<c.kv;h++){float*p=s->k+h*hd;rms(p,p,l->kn,hd);rope(p,cs,sn,hd);}
size_t base=(size_t)i*s->cap*k;for(unsigned j=0;j<k;j++){s->keys[base+(size_t)pos*k+j]=s->k[j];s->vals[base+(size_t)pos*k+j]=s->v[j];}
for(unsigned h=0;h<c.heads;h++){unsigned kh=h/(c.heads/c.kv);float max=-3.4e38f;for(unsigned t=0;t<=pos;t++){const float*key=s->keys+base+(size_t)t*k+kh*hd;float d=0;for(unsigned j=0;j<hd;j++)d+=s->q[h*hd+j]*key[j];d/=sqroot((float)hd);s->score[t]=d;if(d>max)max=d;}float sum=0;for(unsigned t=0;t<=pos;t++){s->score[t]=ex(s->score[t]-max);sum+=s->score[t];}/* Normalize once and accumulate in chronological order with contiguous V loads. */float *att=s->att+h*hd;for(unsigned j=0;j<hd;j++)att[j]=0;for(unsigned t=0;t<=pos;t++){float a=s->score[t]/sum;const float *v=s->vals+base+(size_t)t*k+kh*hd;for(unsigned j=0;j<hd;j++)att[j]+=a*v[j];}}
quant(s,s->att,q);mv(s,l->o,s->tmp,c.dim,q);for(unsigned j=0;j<c.dim;j++)s->x[j]+=s->tmp[j];rms(s->n,s->x,l->fn,c.dim);quant(s,s->n,c.dim);mv(s,l->gate,s->gate,c.ff,c.dim);mv(s,l->up,s->up,c.ff,c.dim);for(unsigned j=0;j<c.ff;j++){float a=s->gate[j];float sig=a>=0?1/(1+ex(-a)):ex(a)/(1+ex(a));s->gate[j]=a*sig*s->up[j];}quant(s,s->gate,c.ff);mv(s,l->down,s->tmp,c.dim,c.ff);for(unsigned j=0;j<c.dim;j++)s->x[j]+=s->tmp[j];}
if(logits){rms(s->n,s->x,m->norm,c.dim);quant(s,s->n,c.dim);mv(s,m->emb,logits,c.vocab,c.dim);}s->pos++;return 1;}
