#ifndef AICORE_TOOL_REGISTRY_H
#define AICORE_TOOL_REGISTRY_H

#include <stddef.h>

#define ADE_TOOL_NAME 32u
#define ADE_TOOL_PATH 512u
#define ADE_TOOL_CAP 8u

typedef enum { ADE_TOOL_READ_FILE = 1, ADE_TOOL_WRITE_REPORT = 2 } AdeToolKind;
typedef struct { AdeToolKind kind; char path[ADE_TOOL_PATH]; } AdeToolCall;
typedef int (*AdeToolHandler)(const AdeToolCall *call, void *ctx);
typedef struct { AdeToolKind kind; unsigned capability; AdeToolHandler handler; } AdeTool;
typedef struct { AdeTool tools[ADE_TOOL_CAP]; unsigned count; } AdeToolRegistry;

void ade_tools_init(AdeToolRegistry *registry);
int ade_tools_register(AdeToolRegistry *registry, AdeToolKind kind, unsigned capability, AdeToolHandler handler);
int ade_tools_execute(const AdeToolRegistry *registry, const AdeToolCall *call, unsigned capabilities, void *ctx);
int ade_tools_has(const AdeToolRegistry *registry, AdeToolKind kind);

#endif
