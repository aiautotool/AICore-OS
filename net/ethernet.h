#ifndef AICORE_ETHERNET_H
#define AICORE_ETHERNET_H
#include <stdint.h>
#include <stddef.h>
uint16_t net_l4_checksum(const unsigned char[4],const unsigned char[4],unsigned,const unsigned char*,size_t);
uint16_t net_checksum(const void*,size_t);
/* In-place reply for ARP request or IPv4 ICMP echo request. Returns length or 0. */
size_t net_reply(unsigned char*,size_t,const unsigned char mac[6],const unsigned char ip[4]);
#endif
