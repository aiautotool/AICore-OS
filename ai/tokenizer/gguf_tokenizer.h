#ifndef AICORE_GGUF_TOKENIZER_H
#define AICORE_GGUF_TOKENIZER_H
#include "tokenizer.h"
#include "pmm.h"
/* Import Qwen3 GPT-2 byte BPE metadata into native ATK1 tables in guest RAM.
   No ownership transfer of GGUF bytes. Success retains one PMM allocation. */
int gguf_tok_open(Tok*,Pmm*,const void*,size_t,unsigned vocab);
#endif
