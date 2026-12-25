#include "task_engine.h"
#include <assert.h>
#include <stdio.h>

static int runs;
static int flaky(unsigned id, void *ctx) {
    (void)id; (void)ctx;
    return ++runs >= 2;
}

int main(void) {
    AdeTaskEngine engine;
    unsigned first, second;
    AdeTask snapshot;
    ade_task_engine_init(&engine);
    assert(ade_task_submit(&engine, 1u, &first));
    assert(ade_task_submit(&engine, 0u, &second));
    assert(ade_task_get(&engine, first, &snapshot) && snapshot.state == ADE_TASK_QUEUED);
    assert(ade_task_cancel(&engine, second));
    assert(ade_task_history(&engine, 0u, &snapshot) && snapshot.state == ADE_TASK_CANCELLED);
    assert(ade_task_run_next(&engine, flaky, 0));
    assert(ade_task_get(&engine, first, &snapshot) && snapshot.state == ADE_TASK_QUEUED && snapshot.attempts == 1u);
    assert(ade_task_run_next(&engine, flaky, 0));
    assert(ade_task_get(&engine, first, &snapshot) && snapshot.state == ADE_TASK_SUCCEEDED && snapshot.attempts == 2u);
    assert(!ade_task_run_next(&engine, flaky, 0));
    puts("PASS task engine lifecycle, retry, cancellation and history");
    return 0;
}
