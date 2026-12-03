#ifndef AICORE_TASK_ENGINE_H
#define AICORE_TASK_ENGINE_H

#define ADE_TASK_CAP 16u
#define ADE_TASK_HISTORY_CAP 16u

typedef enum {
    ADE_TASK_EMPTY = 0,
    ADE_TASK_QUEUED,
    ADE_TASK_RUNNING,
    ADE_TASK_SUCCEEDED,
    ADE_TASK_FAILED,
    ADE_TASK_CANCELLED
} AdeTaskState;

typedef struct {
    unsigned id;
    AdeTaskState state;
    unsigned attempts;
    unsigned max_retries;
} AdeTask;

typedef int (*AdeTaskRunner)(unsigned id, void *ctx);

typedef struct {
    AdeTask tasks[ADE_TASK_CAP];
    AdeTask history[ADE_TASK_HISTORY_CAP];
    unsigned next_id;
    unsigned history_count;
    unsigned history_next;
} AdeTaskEngine;

void ade_task_engine_init(AdeTaskEngine *engine);
int ade_task_submit(AdeTaskEngine *engine, unsigned max_retries, unsigned *id);
int ade_task_cancel(AdeTaskEngine *engine, unsigned id);
int ade_task_run_next(AdeTaskEngine *engine, AdeTaskRunner runner, void *ctx);
int ade_task_get(const AdeTaskEngine *engine, unsigned id, AdeTask *out);
int ade_task_history(const AdeTaskEngine *engine, unsigned index, AdeTask *out);
const char *ade_task_state_name(AdeTaskState state);

#endif
