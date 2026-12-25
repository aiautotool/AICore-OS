#include "task_engine.h"

static AdeTask *find(AdeTaskEngine *e, unsigned id) {
    if (!e || !id) return 0;
    for (unsigned i = 0; i < ADE_TASK_CAP; ++i)
        if (e->tasks[i].state != ADE_TASK_EMPTY && e->tasks[i].id == id) return &e->tasks[i];
    return 0;
}

static void save(AdeTaskEngine *e, const AdeTask *task) {
    e->history[e->history_next] = *task;
    e->history_next = (e->history_next + 1u) % ADE_TASK_HISTORY_CAP;
    if (e->history_count < ADE_TASK_HISTORY_CAP) ++e->history_count;
}

void ade_task_engine_init(AdeTaskEngine *e) {
    if (e) *e = (AdeTaskEngine){.next_id = 1u};
}

int ade_task_submit(AdeTaskEngine *e, unsigned max_retries, unsigned *id) {
    if (!e || !id) return 0;
    for (unsigned i = 0; i < ADE_TASK_CAP; ++i) {
        if (e->tasks[i].state == ADE_TASK_EMPTY) {
            unsigned candidate = e->next_id++;
            if (!candidate) candidate = e->next_id++;
            e->tasks[i] = (AdeTask){candidate, ADE_TASK_QUEUED, 0u, max_retries};
            *id = candidate;
            return 1;
        }
    }
    return 0;
}

int ade_task_cancel(AdeTaskEngine *e, unsigned id) {
    AdeTask *task = find(e, id);
    if (!task || (task->state != ADE_TASK_QUEUED && task->state != ADE_TASK_RUNNING)) return 0;
    task->state = ADE_TASK_CANCELLED;
    save(e, task);
    *task = (AdeTask){0};
    return 1;
}

int ade_task_run_next(AdeTaskEngine *e, AdeTaskRunner runner, void *ctx) {
    if (!e || !runner) return 0;
    AdeTask *task = 0;
    for (unsigned i = 0; i < ADE_TASK_CAP; ++i)
        if (e->tasks[i].state == ADE_TASK_QUEUED) { task = &e->tasks[i]; break; }
    if (!task) return 0;
    task->state = ADE_TASK_RUNNING;
    ++task->attempts;
    int ok = runner(task->id, ctx);
    if (ok) task->state = ADE_TASK_SUCCEEDED;
    else if (task->attempts <= task->max_retries) task->state = ADE_TASK_QUEUED;
    else task->state = ADE_TASK_FAILED;
    if (task->state == ADE_TASK_SUCCEEDED || task->state == ADE_TASK_FAILED) {
        save(e, task);
        *task = (AdeTask){0};
    }
    return 1;
}

int ade_task_get(const AdeTaskEngine *e, unsigned id, AdeTask *out) {
    if (!e || !out || !id) return 0;
    for (unsigned i = 0; i < ADE_TASK_CAP; ++i)
        if (e->tasks[i].state != ADE_TASK_EMPTY && e->tasks[i].id == id) { *out = e->tasks[i]; return 1; }
    for (unsigned i = 0; i < e->history_count; ++i) {
        unsigned pos = (e->history_next + ADE_TASK_HISTORY_CAP - 1u - i) % ADE_TASK_HISTORY_CAP;
        if (e->history[pos].id == id) { *out = e->history[pos]; return 1; }
    }
    return 0;
}

int ade_task_history(const AdeTaskEngine *e, unsigned index, AdeTask *out) {
    if (!e || !out || index >= e->history_count) return 0;
    *out = e->history[(e->history_next + ADE_TASK_HISTORY_CAP - 1u - index) % ADE_TASK_HISTORY_CAP];
    return 1;
}

const char *ade_task_state_name(AdeTaskState state) {
    switch (state) {
    case ADE_TASK_QUEUED: return "queued";
    case ADE_TASK_RUNNING: return "running";
    case ADE_TASK_SUCCEEDED: return "succeeded";
    case ADE_TASK_FAILED: return "failed";
    case ADE_TASK_CANCELLED: return "cancelled";
    default: return "empty";
    }
}
