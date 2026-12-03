#ifndef REST_H
#define REST_H
#include <stddef.h>
#include <stdint.h>
#include "qwen.h"
#define REST_CHAT_MAX_TOKENS 512u
#define REST_CHAT_TEXT_CAP 32768u
extern char rest_chat_text[REST_CHAT_TEXT_CAP];
unsigned rest_workers(void);
const char *rest_backend(void);
int rest_selftest_ok(void);
uint64_t rest_ticks(void);
uint64_t rest_prefill(void);
uint64_t rest_decode(void);
void rest_profile_control(int enabled);
int rest_profile_enabled(void);
int rest_profile_valid(void);
const QWProfile *rest_profile(void);
void rest_init(void);
void rest_poll(void);
void rest_reset(void);
void rest_network_request(const unsigned char*,size_t,void(*)(unsigned char),void(*)(void));
int rest_network_enabled(void);
void rest_network_set_enabled(int enabled);
/* Callbacks execute synchronously on the single guest CPU. */
int rest_tiny(const char *prompt,unsigned max,char *out,size_t cap);
int rest_qwen(const unsigned *ids,unsigned n,unsigned max,unsigned *out);
unsigned rest_qwen_context(void);
int rest_chat_ready(void);
typedef void (*RestChatEmit)(const char *text); /* NULL text = begin response */
int rest_chat_stream(const char *prompt,unsigned max,RestChatEmit emit,unsigned *input,unsigned *output,int *stop);
int rest_chat_interactive(const char *prompt,unsigned max,RestChatEmit emit,unsigned *input,unsigned *output,int *stop);
int rest_chat(const char *prompt,unsigned max,char *out,size_t cap,unsigned *input,unsigned *output,int *stop);
#endif
