#ifndef AICORE_TCP_H
#define AICORE_TCP_H
#include <stdint.h>
#include <stddef.h>
/* Single IPv4 HTTP socket, BSP-owned. Driver calls ingress, service runs outside RX. */
void tcp_init(const unsigned char mac[6],const unsigned char ip[4],int (*send)(const unsigned char*,unsigned),void (*poll)(void),uint64_t (*clock)(void),uint64_t hz);
void tcp_input(const unsigned char*,size_t);
void tcp_service(void);
void tcp_write(unsigned char);
void tcp_flush(void);
unsigned tcp_connections(void);
unsigned tcp_retries(void);
#endif
