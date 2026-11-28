#ifndef MODEL_H
#define MODEL_H
#include "weights.h"
static float ai_exp(float x) {
    if(x < -40.0f) return 0.0f;
    /* Range reduction followed by 6-term Taylor; input is nonpositive. */
    unsigned n=0; while(x < -0.5f){x *= 0.5f; ++n;}
    float a=1.0f+x*(1.0f+x*(0.5f+x*(0.166666667f+x*(0.041666667f+x*(0.008333333f+x*0.001388889f)))));
    while(n--) a*=a;
    return a;
}
static void mm(const float *x,const float *w,float *y,unsigned cols) {
    for(unsigned j=0;j<cols;j++){float s=0;for(unsigned k=0;k<D;k++)s+=x[k]*w[k*cols+j];y[j]=s;}
}
/* One-layer causal, single-head transformer: embedding, QKV, softmax,
   residual projection, ReLU feed-forward, residual, vocabulary logits. */
static void ai_forward(const unsigned *ids,unsigned n,float logits[V]) {
    float x[T][D], q[D], k[T][D], v[T][D], a[T], z[D], h[D], tmp[D];
    if(n==0 || n>T) return;
    for(unsigned i=0;i<n;i++){
        for(unsigned j=0;j<D;j++) x[i][j]=emb[ids[i]*D+j]+pos[i*D+j];
        mm(x[i],wk,k[i],D); mm(x[i],wv,v[i],D);
    }
    mm(x[n-1],wq,q,D); float max=-3.4e38f;
    for(unsigned i=0;i<n;i++){float s=0;for(unsigned j=0;j<D;j++)s+=q[j]*k[i][j];a[i]=s*0.25f;if(a[i]>max)max=a[i];}
    float sum=0;for(unsigned i=0;i<n;i++){a[i]=ai_exp(a[i]-max);sum+=a[i];}
    for(unsigned j=0;j<D;j++){z[j]=0;for(unsigned i=0;i<n;i++)z[j]+=a[i]/sum*v[i][j];}
    mm(z,wo,tmp,D);for(unsigned j=0;j<D;j++)z[j]=tmp[j]+x[n-1][j];
    mm(z,w1,h,D);for(unsigned j=0;j<D;j++)if(h[j]<0)h[j]=0;
    mm(h,w2,tmp,D);for(unsigned j=0;j<D;j++)z[j]+=tmp[j];
    mm(z,out,logits,V);
}
static unsigned ai_next(const unsigned *ids,unsigned n){float l[V];ai_forward(ids,n,l);unsigned b=1;for(unsigned i=2;i<V;i++)if(l[i]>l[b])b=i;return b;}
static int eq(const char *a,const char *b){while(*a && *a==*b){a++;b++;}return *a==*b;}
static int ai_token(const char *s){for(unsigned i=2;i<V;i++)if(eq(s,vocab[i]))return (int)i;return -1;}
static int ai_selftest(void){unsigned ids[2]={0,(unsigned)ai_token("ai")};float l[V];ai_forward(ids,2,l);for(unsigned i=0;i<V;i++){float e=l[i]-test_logits[i];if(e<0)e=-e;if(!(e<0.003f))return 0;}return 1;}
#endif
