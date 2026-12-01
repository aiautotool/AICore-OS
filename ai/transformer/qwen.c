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
static void rms(float *y,const float*x,const float*w,unsigned n,float eps){float v=0;for(unsigned i=0;i<n;i++)v+=x[i]*x[i];float d=1/sqroot(v/n+eps);for(unsigned i=0;i<n;i++)y[i]=x[i]*d*w[i];}
/* RoPE angles depend only on position, not layer or head. Compute once. */
static void rope_angles(const float*f,unsigned hd,unsigned pos,float*cs,float*sn){for(unsigned i=0;i<hd/2;i++){double a=(double)f[i]*pos;double c,s;
#ifdef __aarch64__
arm_sincos(a,&c,&s);
#else
__asm__("fsincos":"=t"(c),"=u"(s):"0"(a));
#endif
cs[i]=(float)c;sn[i]=(float)s;}}
static void rope(float*x,const float*cs,const float*sn,unsigned hd){for(unsigned i=0;i<hd/2;i++){float x0=x[i],x1=x[i+hd/2];x[i]=x0*cs[i]-x1*sn[i];x[i+hd/2]=x1*cs[i]+x0*sn[i];}}
int qw_open(QWModel*m,const void*data,size_t len){m->gg=0;const unsigned char*p=data;if(len<32||((uintptr_t)data&3))return 0;const uint32_t*h=(const uint32_t*)take(&p,&len,32);if(h[0]!=0x31575141)return 0;QWConfig c={h[1],h[2],h[3],h[4],h[5],h[6],h[7]};if(!c.dim||c.dim>8192||c.dim%32||!c.ff||c.ff>32768||c.ff%32||!c.heads||c.heads>128||!c.kv||c.heads%c.kv||!c.hd||c.hd>256||c.hd%2||((c.heads*c.hd)%32)||!c.layers||c.layers>QW_MAX_LAYERS||!c.vocab||c.vocab>262144)return 0;m->c=c;unsigned q=c.heads*c.hd,k=c.kv*c.hd;
/* Pad every tensor to a 4-byte boundary for aligned float arrays. */
#define GET(dst,T,n) do{size_t bytes=(size_t)(n)*sizeof(T);dst=(const T*)take(&p,&len,(bytes+3)&~(size_t)3);if(!(dst))return 0;}while(0)
#define MAT(dst,r,col) GET(dst,Q8,(size_t)(r)*(col)/32)
GET(m->rope,float,c.hd/2);MAT(m->emb,c.vocab,c.dim);GET(m->norm,float,c.dim);
for(unsigned i=0;i<c.layers;i++){QWLayer*l=&m->l[i];GET(l->an,float,c.dim);GET(l->fn,float,c.dim);GET(l->qn,float,c.hd);GET(l->kn,float,c.hd);MAT(l->q,q,c.dim);MAT(l->k,k,c.dim);MAT(l->v,k,c.dim);MAT(l->o,c.dim,q);MAT(l->gate,c.ff,c.dim);MAT(l->up,c.ff,c.dim);MAT(l->down,c.dim,c.ff);}
#undef MAT
#undef GET
return len==0;}
void qw_from_gguf(QWModel*m,const GgModel*g){m->c=(QWConfig){g->dim,g->ff,g->heads,g->kv,g->hd,g->layers,g->vocab};m->gg=g;m->rope=g->rope;m->norm=g->norm;}
size_t qw_workspace(const QWModel*m,unsigned cap){if(!cap||cap>32768)return 0;QWConfig c=m->c;size_t q=c.heads*c.hd,k=c.kv*c.hd, max=c.ff>c.dim?c.ff:c.dim;if(q>max)max=q;size_t count=3*(size_t)c.dim+2*q+2*k+2*(size_t)c.ff+cap+2*(size_t)c.layers*cap*k;return count*sizeof(float)+max/32*sizeof(Q8);}
int qw_init(QWState*s,const QWModel*m,unsigned cap,void*work,size_t len,Dot32 dot){size_t req=qw_workspace(m,cap);if(!req||req>len||!dot||((uintptr_t)work&3))return 0;QWConfig c=m->c;size_t q=c.heads*c.hd,k=c.kv*c.hd;float *p=work;s->m=m;s->pos=0;s->cap=cap;s->dot=dot;s->yield=0;s->yield_ctx=0;s->profile=0;s->clock=0;
#define ALLOC(a,n) s->a=p;p+=(n)
ALLOC(x,c.dim);ALLOC(n,c.dim);ALLOC(tmp,c.dim);ALLOC(q,q);ALLOC(att,q);ALLOC(k,k);ALLOC(v,k);ALLOC(gate,c.ff);ALLOC(up,c.ff);ALLOC(score,cap);ALLOC(keys,(size_t)c.layers*cap*k);ALLOC(vals,(size_t)c.layers*cap*k);
#undef ALLOC
s->quant=(Q8*)p;return 1;}
void qw_profile_attach(QWState*s,QWProfile*p,uint64_t (*clock)(void)){s->profile=p;s->clock=clock;}
#define PROFILE_START(s) ((s)->profile&&(s)->clock?(s)->clock():0)
#define PROFILE_END(s,field,t) do{if((s)->profile&&(s)->clock)(s)->profile->field+=(s)->clock()-(t);}while(0)
static void quant(QWState*s,const float*x,unsigned n){q8_quantize(x,s->quant,n);}
static void mv(QWState*s,const Q8*w,const GgTensor*g,const float*x,float*y,unsigned r,unsigned n){if(!g||g->type==8)q8_matvec(g?(const Q8*)g->data:w,s->quant,y,r,n,s->dot);else gguf_matvec_dispatch(g,x,y,s->dot);}
static void rope_pair(float*x,const float*cs,const float*sn,unsigned hd,int adjacent){if(!adjacent){rope(x,cs,sn,hd);return;}for(unsigned i=0;i<hd/2;i++){float a=x[2*i],b=x[2*i+1];x[2*i]=a*cs[i]-b*sn[i];x[2*i+1]=b*cs[i]+a*sn[i];}}
int qw_step(QWState*s,unsigned token,float*logits){const QWModel*m=s->m;QWConfig c=m->c;const GgModel*g=m->gg;float eps=g?g->eps:1e-6f;int adjacent=g&&g->arch==2;if(token>=c.vocab||s->pos>=s->cap)return 0;unsigned pos=s->pos,hd=c.hd,q=c.heads*hd,k=c.kv*hd;float cs[128],sn[128];rope_angles(m->rope,hd,pos,cs,sn);if(g){if(!gguf_row(&g->emb,token,s->x))return 0;if(g->arch==3){float scale=sqroot((float)c.dim);for(unsigned j=0;j<c.dim;j++)s->x[j]*=scale;}}else{const Q8*emb=m->emb+(size_t)token*c.dim/32;for(unsigned i=0;i<c.dim/32;i++){float scale=half_float(emb[i].scale);for(unsigned j=0;j<32;j++)s->x[i*32+j]=scale*emb[i].v[j];}}
for(unsigned i=0;i<c.layers;i++){if(s->yield&&!s->yield(s->yield_ctx))return 0;const QWLayer*l=&m->l[i];const GgLayer*a=g?&g->l[i]:0;uint64_t phase=PROFILE_START(s);rms(s->n,s->x,a?a->an:l->an,c.dim,eps);if(!a||a->q.type==8||a->k.type==8||a->v.type==8){quant(s,s->n,c.dim);}if(a){const GgTensor*group[]={&a->q,&a->k,&a->v};float*out[]={s->q,s->k,s->v};gguf_matvec_group(group,s->n,s->quant,out,3,s->dot);}else{mv(s,l->q,0,s->n,s->q,q,c.dim);mv(s,l->k,0,s->n,s->k,k,c.dim);mv(s,l->v,0,s->n,s->v,k,c.dim);}
PROFILE_END(s,qkv,phase);phase=PROFILE_START(s);
for(unsigned h=0;h<c.heads;h++){float*p=s->q+h*hd;if(!a||a->qn)rms(p,p,a?a->qn:l->qn,hd,eps);rope_pair(p,cs,sn,hd,adjacent);}for(unsigned h=0;h<c.kv;h++){float*p=s->k+h*hd;if(!a||a->kn)rms(p,p,a?a->kn:l->kn,hd,eps);rope_pair(p,cs,sn,hd,adjacent);}
size_t base=(size_t)i*s->cap*k;for(unsigned j=0;j<k;j++){s->keys[base+(size_t)pos*k+j]=s->k[j];s->vals[base+(size_t)pos*k+j]=s->v[j];}
unsigned first=g&&g->window&&pos>=g->window?pos-g->window+1:0;for(unsigned h=0;h<c.heads;h++){unsigned kh=h/(c.heads/c.kv);float max=-3.4e38f;for(unsigned t=first;t<=pos;t++){const float*key=s->keys+base+(size_t)t*k+kh*hd;float d=0;for(unsigned j=0;j<hd;j++)d+=s->q[h*hd+j]*key[j];d/=sqroot((float)hd);s->score[t]=d;if(d>max)max=d;}float sum=0;for(unsigned t=first;t<=pos;t++){s->score[t]=ex(s->score[t]-max);sum+=s->score[t];}/* Normalize once and accumulate in chronological order with contiguous V loads. */float *att=s->att+h*hd;for(unsigned j=0;j<hd;j++)att[j]=0;for(unsigned t=first;t<=pos;t++){float a=s->score[t]/sum;const float *v=s->vals+base+(size_t)t*k+kh*hd;for(unsigned j=0;j<hd;j++)att[j]+=a*v[j];}}
PROFILE_END(s,attention,phase);phase=PROFILE_START(s);
if(!a||a->o.type==8){quant(s,s->att,q);}mv(s,a?0:l->o,a?&a->o:0,s->att,s->tmp,c.dim,q);for(unsigned j=0;j<c.dim;j++)s->x[j]+=s->tmp[j];PROFILE_END(s,output,phase);phase=PROFILE_START(s);rms(s->n,s->x,a?a->fn:l->fn,c.dim,eps);if(!a||a->gate.type==8||a->up.type==8){quant(s,s->n,c.dim);}if(a){const GgTensor*group[]={&a->gate,&a->up};float*out[]={s->gate,s->up};gguf_matvec_group(group,s->n,s->quant,out,2,s->dot);}else{mv(s,l->gate,0,s->n,s->gate,c.ff,c.dim);mv(s,l->up,0,s->n,s->up,c.ff,c.dim);}for(unsigned j=0;j<c.ff;j++){float a=s->gate[j];float sig=a>=0?1/(1+ex(-a)):ex(a)/(1+ex(a));if(g&&g->arch==3){float z=1.5957691216f*(a+.044715f*a*a*a);float cdf=z>=0?1/(1+ex(-z)):ex(z)/(1+ex(z));s->gate[j]=a*cdf*s->up[j];}else s->gate[j]=a*sig*s->up[j];}if(!a||a->down.type==8){quant(s,s->gate,c.ff);}mv(s,a?0:l->down,a?&a->down:0,s->gate,s->tmp,c.dim,c.ff);for(unsigned j=0;j<c.dim;j++)s->x[j]+=s->tmp[j];PROFILE_END(s,ffn,phase);}
if(logits){uint64_t phase=PROFILE_START(s);rms(s->n,s->x,m->norm,c.dim,eps);if(!g||g->out.type==8){quant(s,s->n,c.dim);}mv(s,g?0:m->emb,g?&g->out:0,s->n,logits,c.vocab,c.dim);PROFILE_END(s,logits,phase);}if(s->profile)s->profile->steps++;s->pos++;return 1;}
