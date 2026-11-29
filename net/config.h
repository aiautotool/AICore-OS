#ifndef AICORE_NET_CONFIG_H
#define AICORE_NET_CONFIG_H
#include <stdint.h>
#include <stddef.h>
/* BSP-owned IPv4 control plane, one pending DNS query, one UDP listener. */
extern unsigned char net_ip[4],net_mask[4],net_gateway[4],net_dns[4];
void net_config_init(const unsigned char mac[6],int(*)(const unsigned char*,unsigned),void(*)(void),uint64_t(*)(void),uint64_t);
void net_control_input(const unsigned char*,size_t);
int net_dhcp(void);
unsigned net_dhcp_ready(void);
uint32_t net_lease_seconds(void);
int net_resolve(const char*,unsigned char[4]);
typedef void (*NetUdpRecv)(const unsigned char src[4],uint16_t sport,const void*,size_t);
int net_udp_bind(uint16_t,NetUdpRecv);
int net_udp_send(const unsigned char dst[4],uint16_t sport,uint16_t dport,const void*,size_t);
#endif
