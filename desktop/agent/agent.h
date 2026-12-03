#ifndef AICORE_DESKTOP_AGENT_H
#define AICORE_DESKTOP_AGENT_H
#define ADE_AGENT_INPUT_CAP 128u
#define ADE_AGENT_HISTORY_CAP 4u
typedef enum {
 ADE_AGENT_NONE=0,ADE_AGENT_FILES,ADE_AGENT_SETTINGS,ADE_AGENT_NETWORK,
 ADE_AGENT_MEMORY,ADE_AGENT_MODELS,ADE_AGENT_DIM,ADE_AGENT_STANDARD,
 ADE_AGENT_CHAT,ADE_AGENT_UNSUPPORTED
} AdeAgentAction;
typedef struct {
 char input[ADE_AGENT_INPUT_CAP];unsigned length;
 AdeAgentAction pending,history[ADE_AGENT_HISTORY_CAP];unsigned history_count;
} AdeAgent;
void ade_agent_reset(AdeAgent *a);
/* ASCII key events; backspace removes one UTF-8 code point. */
int ade_agent_edit(AdeAgent *a,int key);
/* Atomically append validated UTF-8 text; length remains a byte count.
 * Reject malformed, control or oversized input without changing the buffer. */
int ade_agent_insert_utf8(AdeAgent *a,const char *text);
/* Opt-in basic Telex composition, with ASCII mode available to the caller. */
int ade_agent_telex_edit(AdeAgent *a,int key);
AdeAgentAction ade_agent_parse(const char *input);
/* Only exact, explicitly supported two-step consumer recipes. */
int ade_agent_plan(const char *input,AdeAgentAction steps[2]);
AdeAgentAction ade_agent_preview(AdeAgent *a);
/* Take only a previously previewed action; edits revoke pending authorization. */
AdeAgentAction ade_agent_confirm(AdeAgent *a);
void ade_agent_record(AdeAgent *a,AdeAgentAction action);
const char *ade_agent_label(AdeAgentAction action);
#endif
