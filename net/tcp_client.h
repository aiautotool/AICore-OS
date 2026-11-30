#ifndef AICORE_TCP_CLIENT_H
#define AICORE_TCP_CLIENT_H
#include "tcp_wire.h"
/* BSP-owned, independent stop-and-wait client handshake. Caller supplies
 * routed IPv4 transport and unpredictable initial sequence number.
 * No blocking or allocation; tick units are supplied by caller. */
enum { TC_IDLE, TC_SYN_SENT, TC_ESTABLISHED, TC_FAILED };
typedef struct {
 unsigned state, attempts;
 uint16_t local, remote, window;
 uint32_t iss, snd, rcv;
 uint64_t deadline, interval;
} TcpClient;
typedef int (*TcpClientEmit)(void *, const TcpWire *);
static inline int tc_emit(TcpClient *c,TcpClientEmit emit,void *ctx,unsigned flags,uint32_t seq){
 TcpWire w={c->local,c->remote,4096,seq,c->rcv,flags,0,0};
 return emit(ctx,&w);
}
static inline int tc_connect(TcpClient *c,uint16_t local,uint16_t remote,uint32_t iss,uint64_t now,uint64_t interval,TcpClientEmit emit,void *ctx){
 if(!c||!emit||!local||local==8080||!remote||!interval||interval>UINT64_MAX/2)return 0;
 *c=(TcpClient){TC_SYN_SENT,1,local,remote,0,iss,iss+1,0,now+interval,interval};
 if(!tc_emit(c,emit,ctx,2,iss)){c->state=TC_FAILED;return 0;}return 1;
}
static inline void tc_tick(TcpClient *c,uint64_t now,TcpClientEmit emit,void *ctx){
 if(!c||!emit||c->state!=TC_SYN_SENT||(uint64_t)(now-c->deadline)>UINT64_MAX/2)return;
 if(c->attempts>=5){c->state=TC_FAILED;return;}
 c->attempts++;c->deadline=now+c->interval;
 if(!tc_emit(c,emit,ctx,2,c->iss))c->state=TC_FAILED;
}
/* Caller must validate source/destination IP and checksum before dispatch. */
static inline int tc_input(TcpClient *c,const TcpWire *w,TcpClientEmit emit,void *ctx){
 if(!c||!w||!emit||w->source!=c->remote||w->destination!=c->local)return 0;
 if(c->state==TC_SYN_SENT){
  if((w->flags&20)==20&&w->acknowledgment==c->snd){c->state=TC_FAILED;return 1;}
  if((w->flags&23)!=18||w->acknowledgment!=c->snd||w->length)return 0;
  c->rcv=w->sequence+1;c->window=w->window;
  if(!tc_emit(c,emit,ctx,16,c->snd)){c->state=TC_FAILED;return 0;}
  c->state=TC_ESTABLISHED;return 1;
 }
 if(c->state==TC_ESTABLISHED&&(w->flags&23)==18&&!w->length&&w->sequence+1==c->rcv&&w->acknowledgment==c->snd)
  return tc_emit(c,emit,ctx,16,c->snd);
 return 0;
}
#endif
