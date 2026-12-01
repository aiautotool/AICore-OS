#include "cpu.h"
Dot32 host_dot(void){return cpu_dot(0);}

#include "qwen.h"
static int cancel_step(void *ctx){unsigned *calls=ctx;(*calls)++;return 0;}
void test_qwen_cancel(QWState *state,unsigned *calls){state->yield=cancel_step;state->yield_ctx=calls;}
const char *test_gguf_name(const GgModel *model){return model->name;}

static uint64_t fake_ticks;
static uint64_t fake_clock(void){return ++fake_ticks;}
void test_profile_attach(QWState *state,QWProfile *profile){fake_ticks=0;qw_profile_attach(state,profile,fake_clock);}
