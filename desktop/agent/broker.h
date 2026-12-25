#ifndef AICORE_AGENT_BROKER_H
#define AICORE_AGENT_BROKER_H
#include "agent.h"
enum {ADE_SCOPE_FILES=1u,ADE_SCOPE_DIAGNOSTICS=2u,ADE_SCOPE_SETTINGS=4u,
 ADE_SCOPE_APPEARANCE=8u,ADE_SCOPE_CHAT=16u,ADE_SCOPE_ALL=31u};
typedef enum {ADE_BROKER_NONE=0,ADE_BROKER_OK,ADE_BROKER_DENIED,
 ADE_BROKER_INVALID,ADE_BROKER_BUSY,ADE_BROKER_FAILED} AdeBrokerStatus;
#define ADE_AUDIT_CAP 8u
typedef struct {AdeAgentAction action;AdeBrokerStatus status;} AdeAudit;
typedef struct {unsigned allowed,count,next;int busy;AdeAudit audit[ADE_AUDIT_CAP];} AdeBroker;
typedef int (*AdeDispatch)(AdeAgentAction action,void *ctx);
void ade_broker_init(AdeBroker *b);
unsigned ade_broker_scope(AdeAgentAction action);
int ade_broker_set_scope(AdeBroker *b,AdeAgent *a,unsigned scope,int allow);
AdeBrokerStatus ade_broker_execute(AdeBroker *b,AdeAgent *a,AdeDispatch dispatch,void *ctx);
/* A volatile two-step plan; one explicit confirmation consumes one step. */
typedef struct {AdeAgentAction steps[2];unsigned count,next;} AdeWorkflow;
void ade_workflow_cancel(AdeWorkflow *w);
int ade_workflow_preview(AdeWorkflow *w,AdeAgent *a);
int ade_workflow_allowed(const AdeWorkflow *w,const AdeBroker *b);
AdeBrokerStatus ade_workflow_step(AdeWorkflow *w,AdeBroker *b,AdeAgent *a,AdeDispatch dispatch,void *ctx);
int ade_broker_recent(const AdeBroker *b,unsigned index,AdeAudit *out);
const char *ade_broker_status(AdeBrokerStatus status);
#endif
