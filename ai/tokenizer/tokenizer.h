#ifndef TOKENIZER_H
#define TOKENIZER_H
#include <stdint.h>
#include <stddef.h>
typedef struct Tok Tok;
struct Tok {const uint32_t *h,*bytes,*offset,*merges,*ranges; const unsigned char *data; unsigned size;
 unsigned kind,chat_kind,template_present;const void *extra;const unsigned char *types;
 int (*encode)(const Tok*,const char*,unsigned*,unsigned);
};
int tok_open(Tok *t,const void *p,size_t len);
int tok_encode(const Tok *t,const char *s,unsigned *out,unsigned cap);
int tok_chat(const Tok *t,const char *s,unsigned *out,unsigned cap);
int tok_decode(const Tok *t,const unsigned *ids,unsigned n,char *out,unsigned cap);
/* Pending UTF-8 bytes survive across token boundaries. Zero-initialize before use. */
typedef struct {unsigned char pending[4]; unsigned n;} TokDecoder;
int tok_decode_part(const Tok *t,TokDecoder *d,unsigned id,int final,char *out,unsigned cap);
int tok_stop(const Tok *t,unsigned id);
#endif
