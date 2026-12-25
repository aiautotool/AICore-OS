#include "provider.h"
void ai_provider_init(AiProvider *p){if(p)*p=(AiProvider){.mode=AI_LOCAL};}
AiStatus ai_provider_set_mode(AiProvider *p,AiMode mode){
 if(!p||mode<AI_LOCAL||mode>AI_EXTERNAL)return AI_INVALID;
 if(p->busy)return AI_BUSY;
 /* Fail closed until TLS, secure credentials, consent and remote adapter exist. */
 if(mode!=AI_LOCAL)return AI_REMOTE_LOCKED;
 p->mode=AI_LOCAL;return AI_OK;
}
AiStatus ai_provider_policy(const AiProvider *p,AiRoute route){
 if(!p||(route!=AI_ROUTE_LOCAL&&route!=AI_ROUTE_REMOTE))return AI_INVALID;
 if(route!=AI_ROUTE_LOCAL||p->mode!=AI_LOCAL)return AI_REMOTE_LOCKED;
 return AI_OK;
}
AiStatus ai_provider_run(AiProvider *p,const AiLocalBackend *b,const AiRequest *r,AiEmit emit,AiResult *out){
 if(out)*out=(AiResult){0};
 if(!p||!r||!out)return AI_INVALID;
 AiStatus policy=ai_provider_policy(p,r->route);
 if(policy!=AI_OK)return policy;
 if(p->busy)return AI_BUSY;
 if(!b||!b->ready||!b->generate||!emit||!r->prompt||!r->length||r->length>AI_PROVIDER_PROMPT_LIMIT||!r->max_tokens||r->max_tokens>AI_PROVIDER_OUTPUT_LIMIT)return AI_INVALID;
 for(size_t i=0;i<r->length;i++)if(!r->prompt[i])return AI_INVALID;
 if(r->prompt[r->length])return AI_INVALID; /* caller supplies length+1 readable bytes */
 p->busy=1;
 AiStatus status=AI_BACKEND_ERROR;AiResult result={0};
 if(b->cancelled&&b->cancelled())status=AI_CANCELLED;
 else if(!b->ready())status=AI_LOCAL_UNAVAILABLE;
 else {
  int ok=b->generate(r->prompt,r->max_tokens,emit,&result.input_tokens,&result.output_tokens,&result.stop);
  if(b->cancelled&&b->cancelled())status=AI_CANCELLED;
  else if(ok&&result.output_tokens<=r->max_tokens){*out=result;status=AI_OK;}
 }
 p->busy=0;return status;
}
const char *ai_provider_status(AiStatus s){
 switch(s){
 case AI_OK:return "Local response complete";
 case AI_INVALID:return "Invalid request";
 case AI_REMOTE_LOCKED:return "External AI disabled by security policy";
 case AI_LOCAL_UNAVAILABLE:return "No compatible local model loaded";
 case AI_CANCELLED:return "Stopped";
 case AI_BUSY:return "AI is busy";
 default:return "Local model could not complete request";
 }
}
