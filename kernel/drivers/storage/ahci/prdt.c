#include <ahci.h>
#include <types.h>
#include <string.h>

struct prdt_entry {
    uint32_t dba;
    uint32_t dbau;
    uint32_t reserved;
    uint32_t dbc;
} __attribute__((packed));

struct ahci_cmd_table {
    uint8_t  cfis[64];
    uint8_t  acmd[16];
    uint8_t  reserved[48];
    struct prdt_entry prdt[];
} __attribute__((packed));

#define PRDT_DBC_INTERRUPT  (1U << 31)
#define PRDT_MAX_BYTES      (4 * 1024 * 1024)

void prdt_build_entry(struct prdt_entry *entry, uint64_t phys_addr,
                       uint32_t byte_count, int interrupt_on_complete)
{
    entry->dba  = (uint32_t)(phys_addr & 0xFFFFFFFF);
    entry->dbau = (uint32_t)(phys_addr >> 32);
    entry->reserved = 0;

    entry->dbc = (byte_count - 1) & 0x003FFFFF;

    if (interrupt_on_complete) {
        entry->dbc |= PRDT_DBC_INTERRUPT;
    }
}

uint16_t prdt_build_table(void *cmd_table, const void *fis_buffer,
                           uint32_t fis_size, const uint64_t *buffers,
                           const uint32_t *sizes, uint16_t count)
{
    struct ahci_cmd_table *table = (struct ahci_cmd_table *)cmd_table;

    memset(table->cfis, 0, 64);
    memset(table->acmd, 0, 16);
    memset(table->reserved, 0, 48);

    if (fis_buffer && fis_size > 0) {
        if (fis_size > 64) fis_size = 64;
        memcpy(table->cfis, fis_buffer, fis_size);
    }

    uint16_t prdt_count = 0;

    for (uint16_t i = 0; i < count; i++) {
        uint64_t addr = buffers[i];
        uint32_t remaining = sizes[i];

        while (remaining > 0) {
            uint32_t chunk = remaining;
            if (chunk > PRDT_MAX_BYTES) {
                chunk = PRDT_MAX_BYTES;
            }

            int is_last = (i == count - 1) && (remaining <= chunk);

            prdt_build_entry(&table->prdt[prdt_count], addr, chunk, is_last);

            addr += chunk;
            remaining -= chunk;
            prdt_count++;
        }
    }

    return prdt_count;
}

uint32_t prdt_calc_table_size(uint16_t prdt_entries)
{
    return 128 + (prdt_entries * sizeof(struct prdt_entry));
}

uint16_t prdt_build_simple(void *cmd_table, const void *fis_buffer,
                            uint32_t fis_size, uint64_t buffer_phys,
                            uint32_t byte_count)
{
    return prdt_build_table(cmd_table, fis_buffer, fis_size,
                            &buffer_phys, &byte_count, 1);
}
