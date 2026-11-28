#ifndef AICORE_RTL8139_H
#define AICORE_RTL8139_H
#include "pmm.h"
int nic_init(Pmm*);
void nic_poll(void);
unsigned nic_ready(void);
unsigned nic_rx(void);
unsigned nic_tx(void);
#endif
