#ifndef AICORE_GGUF_H
#define AICORE_GGUF_H
#include <stddef.h>
#include <stdint.h>
/* GGUF v3 little-endian dense, single-file subset. */
typedef struct {const unsigned char *data; unsigned type, cols, rows; size_t stride;} GgTensor;
typedef struct {GgTensor q,k,v,o,gate,up,down;const float *an,*fn,*qn,*kn;} GgLayer;
typedef struct {unsigned arch,dim,ff,heads,kv,hd,layers,vocab,context,window;float eps,theta;GgTensor emb,out;const float *norm;GgLayer l[64];float rope[128];} GgModel;
/* arch: 1 Qwen3 (split-half RoPE), 2 classic Llama/Mistral (interleaved RoPE), 3 original Gemma (split-half RoPE). */
int gguf_open(GgModel*,const void*,size_t);
int gguf_row(const GgTensor*,unsigned,float*);
void gguf_matvec(const GgTensor*,const float*,float*);
int gguf_decode(unsigned,const unsigned char*,float*);
#endif
