#include "cpu.h"
Dot32 host_dot(void){return cpu_dot(0);}

#include "qwen.h"
static int cancel_step(void *ctx){unsigned *calls=ctx;(*calls)++;return 0;}
void test_qwen_cancel(QWState *state,unsigned *calls){state->yield=cancel_step;state->yield_ctx=calls;}
const char *test_gguf_name(const GgModel *model){return model->name;}
