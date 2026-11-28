#ifndef TOKENIZER_H
#define TOKENIZER_H
#include <stdint.h>
#include <stddef.h>
typedef struct {const uint32_t *h,*bytes,*offset,*merges,*ranges; const unsigned char *data; unsigned size;} Tok;
int tok_open(Tok *t,const void *p,size_t len);
int tok_encode(const Tok *t,const char *s,unsigned *out,unsigned cap);
int tok_chat(const Tok *t,const char *s,unsigned *out,unsigned cap);
int tok_decode(const Tok *t,const unsigned *ids,unsigned n,char *out,unsigned cap);
int tok_stop(const Tok *t,unsigned id);
#endif
