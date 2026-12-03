#ifndef AICORE_AGENT_ENGINE_H
#define AICORE_AGENT_ENGINE_H

#include <stddef.h>
#include <stdint.h>
#include "tool_registry.h"

#define ADE_ENGINE_PATH 512u
#define ADE_ENGINE_FILES 32u
#define ADE_ENGINE_REPORT 8192u
#define ADE_ENGINE_CONTENT 4096u

enum {
    ADE_CAP_READ_WORKSPACE = 1u << 0,
    ADE_CAP_WRITE_REPORT = 1u << 1,
    ADE_CAP_LOCAL_MODEL = 1u << 2,
    ADE_CAP_CLOUD_NETWORK = 1u << 3
};

typedef enum {
    ADE_STEP_READ_FILE = 1,
    ADE_STEP_WRITE_REPORT = 2
} AdePlanStepType;

typedef struct {
    AdePlanStepType type;
    char path[ADE_ENGINE_PATH];
} AdePlanStep;

typedef struct {
    char request[ADE_ENGINE_CONTENT];
    AdePlanStep steps[ADE_ENGINE_FILES + 1u];
    unsigned count;
} AdeAgentPlan;

typedef enum {
    ADE_ENGINE_IDLE = 0,
    ADE_ENGINE_PLANNED,
    ADE_ENGINE_RUNNING,
    ADE_ENGINE_COMPLETED,
    ADE_ENGINE_CANCELLED,
    ADE_ENGINE_FAILED
} AdeEngineState;

typedef struct {
    char workspace[ADE_ENGINE_PATH];
    char report[ADE_ENGINE_PATH];
    char state_file[ADE_ENGINE_PATH];
    char audit_file[ADE_ENGINE_PATH];
    unsigned capabilities;
    volatile int cancel_requested;
    AdeEngineState state;
    unsigned files_read;
    unsigned bytes_read;
    AdeAgentPlan plan;
    AdeToolRegistry tools;
} AdeAgentEngine;

int ade_engine_init(AdeAgentEngine *engine, const char *workspace, const char *report,
                    const char *state_file, const char *audit_file);
int ade_engine_set_capability(AdeAgentEngine *engine, unsigned capability, int allow);
int ade_engine_plan(AdeAgentEngine *engine, const char *request);
int ade_engine_execute(AdeAgentEngine *engine);
void ade_engine_cancel(AdeAgentEngine *engine);
const char *ade_engine_state_name(AdeEngineState state);

#endif
