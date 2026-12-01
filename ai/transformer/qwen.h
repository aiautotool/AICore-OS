#ifndef AICORE_QWEN_H
#define AICORE_QWEN_H
#include "q8.h"
#include "gguf.h"
#define QW_MAX_LAYERS 64
/* Packed model format: 8 u32 words, then float32 RoPE frequencies,
 * embedding Q8, final RMS weights, then layer tensors in documented order. */
typedef struct {unsigned dim,ff,heads,kv,hd,layers,vocab;} QWConfig;
typedef struct {const float *an,*fn,*qn,*kn;const Q8 *q,*k,*v,*o,*gate,*up,*down;} QWLayer;
typedef struct {QWConfig c;const Q8 *emb;const float *rope,*norm;QWLayer l[QW_MAX_LAYERS];const GgModel *gg;} QWModel;
typedef struct {uint64_t qkv,attention,output,ffn,logits;unsigned steps;} QWProfile;
typedef struct {const QWModel *m;unsigned cap,pos;Dot32 dot;float *x,*n,*q,*k,*v,*att,*tmp,*gate,*up,*score,*keys,*vals;Q8 *quant;int (*yield)(void *);void *yield_ctx;QWProfile *profile;uint64_t (*clock)(void);} QWState;
int qw_open(QWModel*m,const void*data,size_t len);
void qw_from_gguf(QWModel*,const GgModel*);
size_t qw_workspace(const QWModel*m,unsigned cap);
int qw_init(QWState*s,const QWModel*m,unsigned cap,void*work,size_t len,Dot32 dot);
void qw_profile_attach(QWState*,QWProfile*,uint64_t (*clock)(void));
/* logits=NULL skips the vocabulary projection for intermediate prefill tokens. */
int qw_step(QWState*s,unsigned token,float*logits);
#endif
