#include "tool_registry.h"

void ade_tools_init(AdeToolRegistry *r) { if (r) *r = (AdeToolRegistry){0}; }

int ade_tools_register(AdeToolRegistry *r, AdeToolKind kind, unsigned capability, AdeToolHandler handler) {
    if (!r || !kind || !capability || (capability & (capability - 1u)) || !handler || r->count >= ADE_TOOL_CAP) return 0;
    if (ade_tools_has(r, kind)) return 0;
    r->tools[r->count++] = (AdeTool){kind, capability, handler};
    return 1;
}

int ade_tools_execute(const AdeToolRegistry *r, const AdeToolCall *call, unsigned capabilities, void *ctx) {
    if (!r || !call || !call->kind || !call->path[0]) return 0;
    for (unsigned i = 0; i < r->count; ++i) {
        const AdeTool *tool = &r->tools[i];
        if (tool->kind == call->kind) {
            if ((capabilities & tool->capability) != tool->capability) return 0;
            return tool->handler(call, ctx) != 0;
        }
    }
    return 0;
}

int ade_tools_has(const AdeToolRegistry *r, AdeToolKind kind) {
    if (!r || !kind) return 0;
    for (unsigned i = 0; i < r->count; ++i) if (r->tools[i].kind == kind) return 1;
    return 0;
}
