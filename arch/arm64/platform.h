#ifndef AICORE_ARM_PLATFORM_H
#define AICORE_ARM_PLATFORM_H
#include <stdint.h>
/* QEMU virt launch contract: 1 GiB RAM; config and payload are loaded by host. */
#define ARM_CONFIG 0x41000000UL
#define ARM_MODEL_BASE 0x42000000UL
#define ARM_RAM_END 0x80000000UL
#define ARM_UART 0x09000000UL
#define ARM_MAGIC 0x41494337u
static inline uint32_t arm_config(unsigned i){return ((volatile uint32_t*)ARM_CONFIG)[i];}
static inline int arm_config_ok(void){return arm_config(0)==ARM_MAGIC;}
static inline int arm_api_mode(void){return arm_config_ok() && (arm_config(1)==1||arm_config(1)==2);}
static inline int arm_network_mode(void){return arm_config_ok() && arm_config(1)==2;}
static inline void arm_yield(void){__asm__ volatile("yield" ::: "memory");}
static inline uint32_t uart_read(unsigned off){return *(volatile uint32_t*)(ARM_UART+off);}
static inline void uart_write(unsigned off,uint32_t v){*(volatile uint32_t*)(ARM_UART+off)=v;}
static inline void arm_uart_init(void){uart_write(0x30,0);uart_write(0x44,0x7ff);uart_write(0x24,13);uart_write(0x28,1);uart_write(0x2c,0x70);uart_write(0x38,0);uart_write(0x30,0x301);}
static inline int arm_uart_ready(void){return !(uart_read(0x18)&0x10);}
static inline unsigned char arm_uart_get(void){return (unsigned char)uart_read(0);}
static inline void arm_uart_put(unsigned char c){while(uart_read(0x18)&0x20)arm_yield();uart_write(0,c);}
static inline uint64_t arm_ticks(void){uint64_t v;__asm__ volatile("isb; mrs %0,cntvct_el0":"=r"(v)::"memory");return v;}
static inline uint64_t arm_frequency(void){uint64_t v;__asm__ volatile("mrs %0,cntfrq_el0":"=r"(v));return v;}
#endif
