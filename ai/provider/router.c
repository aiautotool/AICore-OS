#include "router.h"

void ai_router_init(AiRouterPolicy *p) { if (p) *p = (AiRouterPolicy){.mode = AI_LOCAL}; }

AiStatus ai_router_route(const AiRouterPolicy *p, AiDataClass data, AiRoute requested, AiRoute *selected) {
    if (!p || !selected || (data < AI_DATA_LOCAL || data > AI_DATA_PUBLIC) ||
        (requested != AI_ROUTE_LOCAL && requested != AI_ROUTE_REMOTE)) return AI_INVALID;
    *selected = AI_ROUTE_LOCAL;
    if (requested == AI_ROUTE_LOCAL) return AI_OK;
    if (p->mode == AI_LOCAL) return AI_REMOTE_LOCKED;
    /* Sensitive content is never eligible for remote routing. */
    if (data != AI_DATA_PUBLIC || !p->cloud_consent || !p->cloud_configured) return AI_REMOTE_LOCKED;
    *selected = AI_ROUTE_REMOTE;
    return AI_OK;
}
