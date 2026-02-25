#ifndef _AXIOM_E1000_H
#define _AXIOM_E1000_H

#include <types.h>

int  e1000_init(uint64_t bar0_phys, uint8_t irq_line);
int  e1000_send(const void *data, uint16_t length);
void e1000_get_mac(uint8_t *mac_out);
void e1000_get_stats(uint64_t *rx_pkts, uint64_t *tx_pkts,
                     uint64_t *rx_bytes, uint64_t *tx_bytes);

#endif
