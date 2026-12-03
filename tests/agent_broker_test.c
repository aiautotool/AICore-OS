#include "broker.h"
#include <assert.h>
#include <stdio.h>
static AdeBroker b;static AdeAgent a;static int calls,fail;
static int dispatch(AdeAgentAction action,void *ctx){
 (void)ctx;assert(action==ADE_AGENT_FILES);calls++;
 assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_BUSY);
 assert(!ade_broker_set_scope(&b,&a,ADE_SCOPE_FILES,0));return !fail;
}
static void preview(void){ade_agent_reset(&a);const char*s="open files";while(*s)assert(ade_agent_edit(&a,*s++));assert(ade_agent_preview(&a)==ADE_AGENT_FILES);}
int main(void){
 ade_broker_init(&b);AdeAudit audit;
 assert(!ade_broker_recent(&b,0,&audit));
 assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_INVALID&&!calls);
 preview();assert(ade_broker_set_scope(&b,&a,ADE_SCOPE_FILES,0));assert(!a.pending&&!a.length);
 preview();assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_DENIED&&!calls&&!a.history_count);
 assert(ade_broker_recent(&b,0,&audit)&&audit.action==ADE_AGENT_FILES&&audit.status==ADE_BROKER_DENIED);
 assert(!ade_broker_set_scope(&b,&a,3,1));assert(!ade_broker_set_scope(&b,&a,32,1));
 assert(ade_broker_set_scope(&b,&a,ADE_SCOPE_FILES,1));
 preview();assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_OK&&calls==1&&a.history_count==1);
 assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_INVALID&&calls==1);
 preview();assert(ade_agent_edit(&a,'x'));assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_INVALID&&calls==1);
 fail=1;preview();assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_FAILED&&calls==2&&a.history_count==1);
 for(unsigned i=0;i<20;i++){preview();assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_FAILED);}
 assert(b.count==ADE_AUDIT_CAP&&!ade_broker_recent(&b,ADE_AUDIT_CAP,&audit));
 assert(ade_broker_recent(&b,7,&audit)&&audit.status==ADE_BROKER_FAILED);
 assert(!ade_broker_scope(ADE_AGENT_UNSUPPORTED)&&!ade_broker_scope((AdeAgentAction)999));
 puts("PASS agent scope revocation, approval consumption, denial, reentrancy and bounded audit");
}
