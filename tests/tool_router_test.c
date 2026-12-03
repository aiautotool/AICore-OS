#include "tool_registry.h"
#include "router.h"
#include <assert.h>
#include <stdio.h>

static int called;
static int handler(const AdeToolCall *call, void *ctx) { (void)ctx; called++; return call->path[0] == '/'; }

int main(void) {
    AdeToolRegistry tools; ade_tools_init(&tools);
    assert(ade_tools_register(&tools, ADE_TOOL_READ_FILE, 1u, handler));
    assert(!ade_tools_register(&tools, ADE_TOOL_READ_FILE, 1u, handler));
    AdeToolCall call = {ADE_TOOL_READ_FILE, "/workspace/a.md"};
    assert(!ade_tools_execute(&tools, &call, 0u, 0));
    assert(ade_tools_execute(&tools, &call, 1u, 0) && called == 1);
    AiRouterPolicy policy; AiRoute selected; ai_router_init(&policy);
    assert(ai_router_route(&policy, AI_DATA_SENSITIVE, AI_ROUTE_REMOTE, &selected) == AI_REMOTE_LOCKED);
    policy.mode = AI_HYBRID; policy.cloud_configured = 1;
    assert(ai_router_route(&policy, AI_DATA_SENSITIVE, AI_ROUTE_REMOTE, &selected) == AI_REMOTE_LOCKED);
    policy.cloud_consent = 1;
    assert(ai_router_route(&policy, AI_DATA_PUBLIC, AI_ROUTE_REMOTE, &selected) == AI_OK && selected == AI_ROUTE_REMOTE);
    puts("PASS typed tool registry, deny-by-default capability and privacy-aware routing");
    return 0;
}
