#ifndef _AXIOM_AHCI_H
#define _AXIOM_AHCI_H

#include <types.h>

int  ahci_init(uint64_t abar_phys);
void ahci_interrupt_handler(void *frame);

int  ahci_port_find_free_slot(volatile uint8_t *base, int port, uint32_t num_slots);
int  ahci_port_wait_ready(volatile uint8_t *base, int port, uint32_t timeout_ms);
int  ahci_port_issue_command(volatile uint8_t *base, int port, int slot);
int  ahci_port_wait_completion(volatile uint8_t *base, int port, int slot, uint32_t timeout_ms);
void ahci_port_setup_command(volatile uint8_t *base, int port, int slot,
                              uint64_t cmd_table_phys, uint16_t fis_len_dwords,
                              uint16_t prdt_count, int is_write);

void     fis_build_h2d(void *fis_buffer, uint8_t command, uint64_t lba,
                        uint16_t sector_count, uint8_t features);
void     fis_build_read(void *fis_buffer, uint64_t lba, uint16_t sector_count);
void     fis_build_write(void *fis_buffer, uint64_t lba, uint16_t sector_count);
void     fis_build_identify(void *fis_buffer);
void     fis_build_flush(void *fis_buffer);
uint16_t fis_get_h2d_size_dwords(void);

uint16_t prdt_build_table(void *cmd_table, const void *fis_buffer,
                           uint32_t fis_size, const uint64_t *buffers,
                           const uint32_t *sizes, uint16_t count);
uint16_t prdt_build_simple(void *cmd_table, const void *fis_buffer,
                            uint32_t fis_size, uint64_t buffer_phys,
                            uint32_t byte_count);
uint32_t prdt_calc_table_size(uint16_t prdt_entries);

typedef void (*ahci_completion_cb)(int port, int slot, int error);
void ahci_register_callback(int port, ahci_completion_cb callback);

#endif
