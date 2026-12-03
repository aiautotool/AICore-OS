#include "provider.h"
#include <assert.h>
#include <stdio.h>
static AiProvider p;
static int available=1,cancelled,called,fail,overshoot,cancel_inside;
static int ready(void){return available;}
static int cancel(void){return cancelled;}
static void emit(const char *s){(void)s;}
static int generate(const char *s,unsigned max,AiEmit e,unsigned *in,unsigned *out,int *stop){
 (void)s;called++;
 assert(ai_provider_set_mode(&p,AI_LOCAL)==AI_BUSY);
 AiRequest nested={"x",1,1,AI_ROUTE_LOCAL};AiResult nr;
 AiLocalBackend b={ready,generate,cancel};
 assert(ai_provider_run(&p,&b,&nested,e,&nr)==AI_BUSY);
 *in=2;*out=overshoot?max+1:1;*stop=0;e("test");
 if(cancel_inside)cancelled=1;
 return !fail;
}
int main(void){
 ai_provider_init(&p);AiLocalBackend b={ready,generate,cancel};
 AiRequest r={"hello",5,64,AI_ROUTE_LOCAL};AiResult o;
 assert(p.mode==AI_LOCAL);
 assert(ai_provider_set_mode(&p,AI_HYBRID)==AI_REMOTE_LOCKED&&p.mode==AI_LOCAL);
 assert(ai_provider_set_mode(&p,AI_EXTERNAL)==AI_REMOTE_LOCKED);
 r.route=AI_ROUTE_REMOTE;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_REMOTE_LOCKED&&!called);
 r.route=AI_ROUTE_LOCAL;available=0;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_LOCAL_UNAVAILABLE&&!called);
 available=1;cancelled=1;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_CANCELLED&&!called);
 cancelled=0;r.max_tokens=513;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_INVALID&&!called);
 r.max_tokens=64;r.length=4;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_INVALID&&!called);
 r.length=6;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_INVALID&&!called);
 r.length=5;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_OK&&called==1&&o.output_tokens==1&&!p.busy);
 fail=1;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_BACKEND_ERROR&&!o.output_tokens&&!p.busy);
 fail=0;overshoot=1;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_BACKEND_ERROR&&!o.output_tokens);
 overshoot=0;cancel_inside=1;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_CANCELLED&&!p.busy);
 p.mode=AI_EXTERNAL;assert(ai_provider_run(&p,&b,&r,emit,&o)==AI_REMOTE_LOCKED);
 puts("PASS provider default-local, remote denial, request bounds, busy, cancellation and failures");
}
