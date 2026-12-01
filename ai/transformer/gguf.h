#ifndef AICORE_GGUF_H
#define AICORE_GGUF_H
#include <stddef.h>
#include <stdint.h>
#include "q8.h"
/* GGUF v3 little-endian dense, single-file subset. */
typedef struct {const unsigned char *data; unsigned type, cols, rows; size_t stride;} GgTensor;
typedef struct {GgTensor q,k,v,o,gate,up,down;const float *an,*fn,*qn,*kn;} GgLayer;
typedef struct {unsigned arch,dim,ff,heads,kv,hd,layers,vocab,context,window;float eps,theta;GgTensor emb,out;const float *norm;GgLayer l[64];float rope[128];char name[96];} GgModel;
/* arch: 1 Qwen3 (split-half RoPE), 2 classic Llama/Mistral (interleaved RoPE), 3 original Gemma (split-half RoPE). */
int gguf_open(GgModel*,const void*,size_t);
int gguf_row(const GgTensor*,unsigned,float*);
void gguf_matvec(const GgTensor*,const float*,float*);
/* Experimental Q4_K x Q8_0 activation; not used by inference dispatch.
   Activation quantization changes results. Caller supplies cols/32 Q8 blocks. */
int gguf_q4k_q8_matvec(const GgTensor*,const Q8*,float*,Dot32);
/* Experimental Q4_K x Q8K-style activation, not enabled in inference. */
int gguf_q4k_q8k_matvec(const GgTensor*,const Q8K*,float*,Dot32);
typedef void (*GgRowsFn)(void *,size_t,size_t);
typedef void (*GgParallel)(size_t,GgRowsFn,void *);
void gguf_set_parallel(GgParallel);
void gguf_matvec_dispatch(const GgTensor*,const float*,float*,Dot32);
void gguf_matvec_group(const GgTensor *const*,const float*,const Q8*,float *const*,unsigned,Dot32);
const char *gguf_k_backend(Dot32);
int gguf_decode(unsigned,const unsigned char*,float*);
#endif
