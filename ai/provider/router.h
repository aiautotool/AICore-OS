#ifndef AICORE_PROVIDER_ROUTER_H
#define AICORE_PROVIDER_ROUTER_H

#include "provider.h"

typedef enum { AI_DATA_LOCAL = 0, AI_DATA_SENSITIVE, AI_DATA_PUBLIC } AiDataClass;
typedef struct { AiMode mode; int cloud_consent; int cloud_configured; } AiRouterPolicy;

void ai_router_init(AiRouterPolicy *policy);
AiStatus ai_router_route(const AiRouterPolicy *policy, AiDataClass data, AiRoute requested, AiRoute *selected);

#endif
