#include "broker.h"
void ade_broker_init(AdeBroker *b){if(b)*b=(AdeBroker){.allowed=ADE_SCOPE_ALL};}
unsigned ade_broker_scope(AdeAgentAction action){
 switch(action){
 case ADE_AGENT_FILES:return ADE_SCOPE_FILES;
 case ADE_AGENT_NETWORK:case ADE_AGENT_MEMORY:return ADE_SCOPE_DIAGNOSTICS;
 case ADE_AGENT_SETTINGS:case ADE_AGENT_MODELS:return ADE_SCOPE_SETTINGS;
 case ADE_AGENT_DIM:case ADE_AGENT_STANDARD:return ADE_SCOPE_APPEARANCE;
 case ADE_AGENT_CHAT:return ADE_SCOPE_CHAT;
 default:return 0;
 }
}
int ade_broker_set_scope(AdeBroker *b,AdeAgent *a,unsigned scope,int allow){
 if(!b||!a||b->busy||!scope||(scope&~ADE_SCOPE_ALL)||(scope&(scope-1)))return 0;
 if(allow)b->allowed|=scope;else b->allowed&=~scope;
 ade_agent_reset(a);return 1;
}
static AdeBrokerStatus record(AdeBroker *b,AdeAgentAction action,AdeBrokerStatus status){
 b->audit[b->next]=(AdeAudit){action,status};b->next=(b->next+1)%ADE_AUDIT_CAP;
 if(b->count<ADE_AUDIT_CAP)b->count++;
 return status;
}
AdeBrokerStatus ade_broker_execute(AdeBroker *b,AdeAgent *a,AdeDispatch dispatch,void *ctx){
 if(!b||!a||!dispatch)return ADE_BROKER_INVALID;
 if(b->busy)return ADE_BROKER_BUSY;
 AdeAgentAction proposed=a->pending,action=ade_agent_confirm(a);
 unsigned scope=ade_broker_scope(action);
 if(!scope)return record(b,ade_broker_scope(proposed)?proposed:ADE_AGENT_NONE,ADE_BROKER_INVALID);
 if(!(b->allowed&scope))return record(b,action,ADE_BROKER_DENIED);
 b->busy=1;int ok=dispatch(action,ctx);b->busy=0;
 if(ok)ade_agent_record(a,action);
 return record(b,action,ok?ADE_BROKER_OK:ADE_BROKER_FAILED);
}
void ade_workflow_cancel(AdeWorkflow *w){if(w)*w=(AdeWorkflow){0};}
int ade_workflow_preview(AdeWorkflow *w,AdeAgent *a){
 if(!w||!a)return 0;
 ade_workflow_cancel(w);a->pending=ADE_AGENT_NONE;
 if(!ade_agent_plan(a->input,w->steps))return 0;
 w->count=2;return 1;
}
int ade_workflow_allowed(const AdeWorkflow *w,const AdeBroker *b){
 if(!w||!b||w->count!=2||w->next>=w->count)return 0;
 for(unsigned i=w->next;i<w->count;i++){
  unsigned scope=ade_broker_scope(w->steps[i]);
  if(!scope||!(b->allowed&scope))return 0;
 }
 return 1;
}
AdeBrokerStatus ade_workflow_step(AdeWorkflow *w,AdeBroker *b,AdeAgent *a,AdeDispatch dispatch,void *ctx){
 if(!w||!b||!a||!dispatch)return ADE_BROKER_INVALID;
 if(b->busy)return ADE_BROKER_BUSY;
 AdeAgentAction fresh[2];
 if(w->count!=2||w->next>=2||!ade_agent_plan(a->input,fresh)||
    fresh[0]!=w->steps[0]||fresh[1]!=w->steps[1]){
  ade_workflow_cancel(w);return record(b,ADE_AGENT_NONE,ADE_BROKER_INVALID);
 }
 if(!ade_workflow_allowed(w,b)){
  for(unsigned i=w->next;i<2;i++)if(!(b->allowed&ade_broker_scope(w->steps[i]))){
   AdeAgentAction denied=w->steps[i];ade_workflow_cancel(w);return record(b,denied,ADE_BROKER_DENIED);
  }
  ade_workflow_cancel(w);return record(b,ADE_AGENT_NONE,ADE_BROKER_INVALID);
 }
 AdeAgentAction action=w->steps[w->next];
 const char *command=action==ADE_AGENT_DIM?"dim wallpaper":action==ADE_AGENT_STANDARD?"normal wallpaper":
                     action==ADE_AGENT_FILES?"open files":action==ADE_AGENT_SETTINGS?"open settings":0;
 /* Reuse the single-action broker; never dispatch arbitrary text or a model proposal. */
 AdeAgent step={0};
 if(!command||!ade_agent_insert_utf8(&step,command)||ade_agent_preview(&step)!=action){
  ade_workflow_cancel(w);return record(b,ADE_AGENT_NONE,ADE_BROKER_INVALID);
 }
 ++w->next;
 AdeBrokerStatus status=ade_broker_execute(b,&step,dispatch,ctx);
 if(status==ADE_BROKER_OK)ade_agent_record(a,action);
 if(status!=ADE_BROKER_OK||w->next>=w->count)ade_workflow_cancel(w);
 return status;
}
int ade_broker_recent(const AdeBroker *b,unsigned index,AdeAudit *out){
 if(!b||!out||index>=b->count||index>=ADE_AUDIT_CAP)return 0;
 *out=b->audit[(b->next+ADE_AUDIT_CAP-1-index)%ADE_AUDIT_CAP];return 1;
}
const char *ade_broker_status(AdeBrokerStatus status){
 switch(status){
 case ADE_BROKER_OK:return "Action dispatched";
 case ADE_BROKER_DENIED:return "Permission denied";
 case ADE_BROKER_INVALID:return "Invalid or expired approval";
 case ADE_BROKER_BUSY:return "Agent is busy";
 case ADE_BROKER_FAILED:return "Action failed";
 default:return "No action";
 }
}
