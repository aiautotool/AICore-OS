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
