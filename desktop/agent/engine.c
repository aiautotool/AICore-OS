#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "engine.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif

/* Some freestanding-oriented libc headers hide this POSIX declaration under feature flags. */
extern char *realpath(const char *path, char *resolved_path);

static int has_suffix(const char *name, const char *suffix) {
    size_t n = strlen(name), s = strlen(suffix);
    return n >= s && strcmp(name + n - s, suffix) == 0;
}

static int supported_file(const char *name) {
    return has_suffix(name, ".txt") || has_suffix(name, ".md") ||
           has_suffix(name, ".csv") || has_suffix(name, ".tsv") ||
           has_suffix(name, ".json");
}

static int append_path(char *out, size_t cap, const char *base, const char *name) {
    int n = snprintf(out, cap, "%s/%s", base, name);
    return n > 0 && (size_t)n < cap;
}

static int collect(AdeAgentEngine *e, const char *dir, unsigned depth) {
    if (depth > 8u || e->plan.count >= ADE_ENGINE_FILES) return 1;
    DIR *dp = opendir(dir);
    if (!dp) return 0;
    struct dirent *entry;
    while ((entry = readdir(dp)) != 0 && e->plan.count < ADE_ENGINE_FILES) {
        if (entry->d_name[0] == '.') continue;
        char path[ADE_ENGINE_PATH];
        if (!append_path(path, sizeof path, dir, entry->d_name)) { closedir(dp); return 0; }
        struct stat st;
        if (lstat(path, &st) != 0) { closedir(dp); return 0; }
        if (S_ISDIR(st.st_mode)) {
            if (!collect(e, path, depth + 1u)) { closedir(dp); return 0; }
        } else if (S_ISREG(st.st_mode) && supported_file(entry->d_name)) {
            AdePlanStep *step = &e->plan.steps[e->plan.count++];
            step->type = ADE_STEP_READ_FILE;
            if (snprintf(step->path, sizeof step->path, "%s", path) >= (int)sizeof step->path) {
                closedir(dp); return 0;
            }
        }
    }
    closedir(dp);
    return 1;
}

static int within_workspace(const AdeAgentEngine *e, const char *path) {
    char root[ADE_ENGINE_PATH], resolved[ADE_ENGINE_PATH];
    if (!realpath(e->workspace, root)) return 0;
    if (!realpath(path, resolved)) {
        /* Reports are new files. Resolve their existing parent before allowing creation. */
        char parent[ADE_ENGINE_PATH];
        if (snprintf(parent, sizeof parent, "%s", path) >= (int)sizeof parent) return 0;
        char *slash = strrchr(parent, '/');
        if (!slash) return 0;
        *slash = 0;
        if (!realpath(parent, resolved)) return 0;
        size_t parent_len = strlen(resolved);
        return strncmp(root, resolved, strlen(root)) == 0 &&
               (resolved[strlen(root)] == '/' || resolved[strlen(root)] == '\0') &&
               (parent_len >= strlen(root));
    }
    size_t n = strlen(root);
    return strncmp(root, resolved, n) == 0 && (resolved[n] == '/' || resolved[n] == '\0');
}

static int read_tool(const AdeToolCall *call, void *ctx) {
    return call && ctx && within_workspace((const AdeAgentEngine *)ctx, call->path);
}

static int report_tool(const AdeToolCall *call, void *ctx) {
    return call && ctx && within_workspace((const AdeAgentEngine *)ctx, call->path);
}

static int audit(AdeAgentEngine *e, const char *event, const char *path, const char *detail) {
    FILE *f = fopen(e->audit_file, "a");
    if (!f) return 0;
    /* Never write file contents or credentials. Paths are reduced to a relative name. */
    const char *shown = path ? strrchr(path, '/') : 0;
    shown = shown ? shown + 1 : (path ? path : "-");
    int ok = fprintf(f, "{\"event\":\"%s\",\"item\":\"%s\",\"detail\":\"%s\"}\n",
                     event, shown, detail ? detail : "-") > 0;
    if (fclose(f) != 0) ok = 0;
    return ok;
}

static int persist(const AdeAgentEngine *e) {
    char tmp[ADE_ENGINE_PATH];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", e->state_file) >= (int)sizeof tmp) return 0;
    FILE *f = fopen(tmp, "w");
    if (!f) return 0;
    int ok = fprintf(f, "state=%s\nfiles_read=%u\nbytes_read=%u\n",
                     ade_engine_state_name(e->state), e->files_read, e->bytes_read) > 0;
    if (fclose(f) != 0 || !ok || rename(tmp, e->state_file) != 0) { unlink(tmp); return 0; }
    return 1;
}

int ade_engine_init(AdeAgentEngine *e, const char *workspace, const char *report,
                    const char *state_file, const char *audit_file) {
    if (!e || !workspace || !report || !state_file || !audit_file) return 0;
    *e = (AdeAgentEngine){0};
    if (snprintf(e->workspace, sizeof e->workspace, "%s", workspace) >= (int)sizeof e->workspace ||
        snprintf(e->report, sizeof e->report, "%s", report) >= (int)sizeof e->report ||
        snprintf(e->state_file, sizeof e->state_file, "%s", state_file) >= (int)sizeof e->state_file ||
        snprintf(e->audit_file, sizeof e->audit_file, "%s", audit_file) >= (int)sizeof e->audit_file) return 0;
    struct stat st;
    if (stat(e->workspace, &st) != 0 || !S_ISDIR(st.st_mode)) return 0;
    ade_tools_init(&e->tools);
    if (!ade_tools_register(&e->tools, ADE_TOOL_READ_FILE, ADE_CAP_READ_WORKSPACE, read_tool) ||
        !ade_tools_register(&e->tools, ADE_TOOL_WRITE_REPORT, ADE_CAP_WRITE_REPORT, report_tool)) return 0;
    e->state = ADE_ENGINE_IDLE;
    return audit(e, "engine_init", 0, "local_only");
}

int ade_engine_set_capability(AdeAgentEngine *e, unsigned capability, int allow) {
    if (!e || !capability || (capability & (capability - 1u))) return 0;
    if (allow) e->capabilities |= capability;
    else e->capabilities &= ~capability;
    return audit(e, allow ? "capability_granted" : "capability_revoked", 0, "explicit_approval");
}

int ade_engine_plan(AdeAgentEngine *e, const char *request) {
    if (!e || !request || !*request || strlen(request) >= ADE_ENGINE_CONTENT) return 0;
    memset(&e->plan, 0, sizeof e->plan);
    snprintf(e->plan.request, sizeof e->plan.request, "%s", request);
    if (!collect(e, e->workspace, 0)) { e->state = ADE_ENGINE_FAILED; return 0; }
    if (!e->plan.count || e->plan.count >= ADE_ENGINE_FILES + 1u) return 0;
    AdePlanStep *report = &e->plan.steps[e->plan.count++];
    report->type = ADE_STEP_WRITE_REPORT;
    snprintf(report->path, sizeof report->path, "%s", e->report);
    e->state = ADE_ENGINE_PLANNED;
    persist(e);
    return audit(e, "plan_created", 0, "typed_read_and_report_plan");
}

int ade_engine_execute(AdeAgentEngine *e) {
    if (!e || e->state != ADE_ENGINE_PLANNED) return 0;
    if (!(e->capabilities & ADE_CAP_READ_WORKSPACE) || !(e->capabilities & ADE_CAP_WRITE_REPORT)) {
        audit(e, "execution_denied", 0, "missing_capability"); e->state = ADE_ENGINE_FAILED; persist(e); return 0;
    }
    e->state = ADE_ENGINE_RUNNING; e->files_read = 0; e->bytes_read = 0; persist(e);
    char report[ADE_ENGINE_REPORT];
    int used = snprintf(report, sizeof report, "# AICore Agent Report\n\nRequest: %s\n\n", e->plan.request);
    if (used < 0 || (size_t)used >= sizeof report) return 0;
    for (unsigned i = 0; i < e->plan.count; ++i) {
        AdePlanStep *step = &e->plan.steps[i];
        if (e->cancel_requested) { e->state = ADE_ENGINE_CANCELLED; audit(e, "task_cancelled", 0, "cooperative_boundary"); persist(e); return 0; }
        if (step->type != ADE_STEP_READ_FILE) continue;
        AdeToolCall read_call = {ADE_TOOL_READ_FILE, ""};
        snprintf(read_call.path, sizeof read_call.path, "%s", step->path);
        if (!ade_tools_execute(&e->tools, &read_call, e->capabilities, e)) { e->state = ADE_ENGINE_FAILED; audit(e, "read_denied", step->path, "tool_capability_or_workspace"); persist(e); return 0; }
        int fd = open(step->path, O_RDONLY | O_NOFOLLOW);
        if (fd < 0) { e->state = ADE_ENGINE_FAILED; audit(e, "read_failed", step->path, strerror(errno)); persist(e); return 0; }
        char content[ADE_ENGINE_CONTENT]; ssize_t n = read(fd, content, sizeof content - 1u); close(fd);
        if (n < 0) { e->state = ADE_ENGINE_FAILED; audit(e, "read_failed", step->path, "io_error"); persist(e); return 0; }
        content[n] = 0;
        int added = snprintf(report + used, sizeof report - (size_t)used, "## %s\n\n%s\n\n", strrchr(step->path, '/') + 1, content);
        if (added < 0 || (size_t)added >= sizeof report - (size_t)used) { e->state = ADE_ENGINE_FAILED; persist(e); return 0; }
        used += added; ++e->files_read; e->bytes_read += (unsigned)n;
        audit(e, "file_read", step->path, "authorized_workspace_read"); persist(e);
    }
    AdeToolCall write_call = {ADE_TOOL_WRITE_REPORT, ""};
    snprintf(write_call.path, sizeof write_call.path, "%s", e->report);
    if (!ade_tools_execute(&e->tools, &write_call, e->capabilities, e)) { e->state = ADE_ENGINE_FAILED; audit(e, "write_denied", e->report, "tool_capability_or_workspace"); persist(e); return 0; }
    /* Never replace an existing report or follow a final-component symlink. */
    int report_fd = open(e->report, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    FILE *out = report_fd < 0 ? 0 : fdopen(report_fd, "w");
    if (report_fd >= 0 && !out) close(report_fd);
    if (!out || fwrite(report, 1u, (size_t)used, out) != (size_t)used) { if (out) fclose(out); e->state = ADE_ENGINE_FAILED; audit(e, "report_failed", e->report, "write_error"); persist(e); return 0; }
    if (fclose(out) != 0) { e->state = ADE_ENGINE_FAILED; audit(e, "report_failed", 0, "close_error"); persist(e); return 0; }
    e->state = ADE_ENGINE_COMPLETED; audit(e, "report_written", e->report, "local_artifact"); persist(e); return 1;
}

void ade_engine_cancel(AdeAgentEngine *e) { if (e) e->cancel_requested = 1; }

const char *ade_engine_state_name(AdeEngineState state) {
    switch (state) { case ADE_ENGINE_PLANNED: return "planned"; case ADE_ENGINE_RUNNING: return "running"; case ADE_ENGINE_COMPLETED: return "completed"; case ADE_ENGINE_CANCELLED: return "cancelled"; case ADE_ENGINE_FAILED: return "failed"; default: return "idle"; }
}
