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
static AdeAgentAction seen[4];static unsigned seen_count;static int workflow_fail;
static int workflow_dispatch(AdeAgentAction action,void *ctx){
 (void)ctx;assert(seen_count<4);seen[seen_count++]=action;return !workflow_fail;
}
static void workflow_tests(void){
 AdeBroker broker;AdeAgent agent={0};AdeWorkflow w={0};AdeAudit audit;
 ade_broker_init(&broker);
 assert(ade_agent_insert_utf8(&agent,"Làm tối hình nền và mở tệp"));
 assert(ade_workflow_preview(&w,&agent)&&w.count==2&&w.next==0);
 assert(!ade_workflow_allowed(&w,&broker));
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_DENIED&&!seen_count);
 assert(ade_broker_set_scope(&broker,&agent,ADE_SCOPE_APPEARANCE,1));
 assert(ade_broker_set_scope(&broker,&agent,ADE_SCOPE_FILES,1));
 assert(ade_broker_set_scope(&broker,&agent,ADE_SCOPE_SETTINGS,1));
 assert(ade_agent_insert_utf8(&agent,"Làm tối hình nền và mở tệp"));
 assert(ade_workflow_preview(&w,&agent));
 assert(ade_workflow_allowed(&w,&broker));
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_OK);
 assert(seen_count==1&&seen[0]==ADE_AGENT_DIM&&w.next==1);
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_OK);
 assert(seen_count==2&&seen[1]==ADE_AGENT_FILES&&!w.count);
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_INVALID&&seen_count==2);
 assert(agent.history_count==2&&agent.history[0]==ADE_AGENT_FILES);
 assert(ade_workflow_preview(&w,&agent));broker.allowed&=~ADE_SCOPE_FILES;
 assert(!ade_workflow_allowed(&w,&broker));
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_DENIED&&seen_count==2&&!w.count);
 assert(ade_broker_recent(&broker,0,&audit)&&audit.action==ADE_AGENT_FILES);
 broker.allowed|=ADE_SCOPE_FILES;
 assert(ade_workflow_preview(&w,&agent));assert(ade_agent_edit(&agent,'x'));
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_INVALID&&seen_count==2);
 ade_agent_reset(&agent);assert(ade_agent_insert_utf8(&agent,"dim wallpaper and open files; shutdown"));
 assert(!ade_workflow_preview(&w,&agent));
 ade_agent_reset(&agent);assert(ade_agent_insert_utf8(&agent,"normal wallpaper and open settings"));
 assert(ade_workflow_preview(&w,&agent));workflow_fail=1;
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_FAILED&&seen_count==3&&!w.count);
 workflow_fail=0;
 assert(ade_workflow_preview(&w,&agent));ade_workflow_cancel(&w);
 assert(ade_workflow_step(&w,&broker,&agent,workflow_dispatch,0)==ADE_BROKER_INVALID&&seen_count==3);
}
int main(void){
 workflow_tests();
 ade_broker_init(&b);AdeAudit audit;
 assert(b.allowed==0);
 preview();assert(ade_broker_execute(&b,&a,dispatch,0)==ADE_BROKER_DENIED&&!calls);
 ade_broker_init(&b);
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
