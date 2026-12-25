#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "engine.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void write_file(const char *path, const char *text) {
    FILE *f = fopen(path, "w"); assert(f); assert(fputs(text, f) >= 0); fclose(f);
}

int main(void) {
    char root[] = "/tmp/aicore-agent-XXXXXX";
    assert(mkdtemp(root));
    char input[512], report[512], state[512], audit[512];
    snprintf(input, sizeof input, "%s/source.md", root);
    snprintf(report, sizeof report, "%s/report.md", root);
    snprintf(state, sizeof state, "%s/state", root);
    snprintf(audit, sizeof audit, "%s/audit.jsonl", root);
    write_file(input, "Quarterly total,42\nActual workspace content.\n");

    AdeAgentEngine e;
    assert(ade_engine_init(&e, root, report, state, audit));
    assert(ade_engine_plan(&e, "Summarize the workspace"));
    assert(!ade_engine_execute(&e)); /* deny by default */
    assert(e.state == ADE_ENGINE_FAILED);
    assert(ade_engine_plan(&e, "Summarize the workspace"));
    assert(ade_engine_set_capability(&e, ADE_CAP_READ_WORKSPACE, 1));
    assert(ade_engine_set_capability(&e, ADE_CAP_WRITE_REPORT, 1));
    assert(ade_engine_execute(&e));
    assert(e.state == ADE_ENGINE_COMPLETED && e.files_read == 1u);
    FILE *f = fopen(report, "r"); assert(f); char text[4096]; size_t n = fread(text, 1, sizeof text - 1u, f); fclose(f); text[n] = 0;
    assert(strstr(text, "Actual workspace content."));
    f = fopen(audit, "r"); assert(f); n = fread(text, 1, sizeof text - 1u, f); fclose(f); text[n] = 0;
    assert(strstr(text, "file_read") && !strstr(text, "Actual workspace content."));
    unlink(input); unlink(report); unlink(state); unlink(audit); rmdir(root);
    puts("PASS agent plan, deny-by-default sandbox, real report, persistence and redacted audit");
    return 0;
}
