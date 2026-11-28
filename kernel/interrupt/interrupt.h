#ifndef AICORE_INTERRUPT_H
#define AICORE_INTERRUPT_H
#include <stdint.h>
/* 1=passed, 0=failed, -1=hosted harness. */
int interrupt_init(void);
unsigned interrupt_ready(void);
unsigned interrupt_breakpoints(void);
unsigned interrupt_timer_ticks(void);
void exception_report(uint64_t vector,uint64_t error,uint64_t pc,uint64_t addr);
#endif
