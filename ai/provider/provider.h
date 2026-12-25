#ifndef AICORE_AI_PROVIDER_H
#define AICORE_AI_PROVIDER_H
#include <stddef.h>
#define AI_PROVIDER_PROMPT_LIMIT 4096u
#define AI_PROVIDER_OUTPUT_LIMIT 512u
typedef enum {AI_LOCAL=0,AI_HYBRID,AI_EXTERNAL} AiMode;
typedef enum {AI_ROUTE_LOCAL=0,AI_ROUTE_REMOTE} AiRoute;
typedef enum {AI_OK=0,AI_INVALID,AI_REMOTE_LOCKED,AI_LOCAL_UNAVAILABLE,AI_CANCELLED,AI_BUSY,AI_BACKEND_ERROR} AiStatus;
typedef void (*AiEmit)(const char *);
typedef struct {
 const char *prompt;
 size_t length;
 unsigned max_tokens;
 AiRoute route;
} AiRequest;
typedef struct {unsigned input_tokens,output_tokens;int stop;} AiResult;
/* The trusted kernel registers only a local backend in this release.
   No remote transport, key or endpoint can be supplied through this API. */
typedef struct {
 int (*ready)(void);
 int (*generate)(const char *,unsigned,AiEmit,unsigned *,unsigned *,int *);
 int (*cancelled)(void);
} AiLocalBackend;
typedef struct {AiMode mode;int busy;} AiProvider;
void ai_provider_init(AiProvider *);
AiStatus ai_provider_set_mode(AiProvider *,AiMode);
AiStatus ai_provider_policy(const AiProvider *,AiRoute);
AiStatus ai_provider_run(AiProvider *,const AiLocalBackend *,const AiRequest *,AiEmit,AiResult *);
const char *ai_provider_status(AiStatus);
#endif
