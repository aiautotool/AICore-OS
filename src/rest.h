#ifndef REST_H
#define REST_H
#include <stddef.h>
#include <stdint.h>
unsigned rest_workers(void);
uint64_t rest_ticks(void);
uint64_t rest_prefill(void);
uint64_t rest_decode(void);
void rest_init(void);
void rest_poll(void);
void rest_reset(void);
/* Callbacks execute synchronously on the single guest CPU. */
int rest_tiny(const char *prompt,unsigned max,char *out,size_t cap);
int rest_qwen(const unsigned *ids,unsigned n,unsigned max,unsigned *out);
unsigned rest_qwen_context(void);
#endif
