#include <ahci.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define KERNEL_VMA  0xFFFFFFFF80000000ULL

struct ahci_cmd_header {
    uint16_t flags;
    uint16_t prdtl;
    uint32_t prdbc;
    uint32_t ctba;
    uint32_t ctbau;
    uint32_t reserved[4];
} __attribute__((packed));

#define CMD_HDR_CFL_MASK    0x001F
#define CMD_HDR_ATAPI       (1 << 5)
#define CMD_HDR_WRITE       (1 << 6)
#define CMD_HDR_PREFETCH    (1 << 7)
#define CMD_HDR_RESET       (1 << 8)
#define CMD_HDR_BIST        (1 << 9)
#define CMD_HDR_CLR_BUSY    (1 << 10)

#define PORT_CLB        0x00
#define PORT_CLBU       0x04
#define PORT_IS         0x10
#define PORT_CI         0x38
#define PORT_TFD        0x20
#define PORT_SERR       0x30

#define TFD_STS_BSY     (1 << 7)
#define TFD_STS_DRQ     (1 << 3)
#define TFD_STS_ERR     (1 << 0)

extern volatile uint8_t *ahci_get_mmio_base(void);

static inline uint32_t port_reg_read(volatile uint8_t *base, int port, uint32_t reg)
{
    return *(volatile uint32_t *)(base + 0x100 + port * 0x80 + reg);
}

static inline void port_reg_write(volatile uint8_t *base, int port,
                                   uint32_t reg, uint32_t val)
{
    *(volatile uint32_t *)(base + 0x100 + port * 0x80 + reg) = val;
}

int ahci_port_find_free_slot(volatile uint8_t *base, int port, uint32_t num_slots)
{
    uint32_t ci   = port_reg_read(base, port, PORT_CI);
    uint32_t sact = port_reg_read(base, port, 0x34);

    uint32_t busy = ci | sact;

    for (uint32_t i = 0; i < num_slots; i++) {
        if (!(busy & (1U << i))) {
            return (int)i;
        }
    }

    return -1;
}

int ahci_port_wait_ready(volatile uint8_t *base, int port, uint32_t timeout_ms)
{
    volatile uint32_t spin = timeout_ms * 1000;

    while (spin--) {
        uint32_t tfd = port_reg_read(base, port, PORT_TFD);
        if (!(tfd & (TFD_STS_BSY | TFD_STS_DRQ))) {
            return 0;
        }
        __asm__ volatile ("pause");
    }

    return -1;
}

int ahci_port_issue_command(volatile uint8_t *base, int port, int slot)
{

    if (ahci_port_wait_ready(base, port, 500) != 0) {
        kprintf("AHCI: Port %d not ready\n", port);
        return -1;
    }

    port_reg_write(base, port, PORT_IS, 0xFFFFFFFF);

    port_reg_write(base, port, PORT_SERR, 0xFFFFFFFF);

    port_reg_write(base, port, PORT_CI, 1U << slot);

    return 0;
}

int ahci_port_wait_completion(volatile uint8_t *base, int port,
                               int slot, uint32_t timeout_ms)
{
    volatile uint32_t spin = timeout_ms * 10000;

    while (spin--) {
        uint32_t ci = port_reg_read(base, port, PORT_CI);
        if (!(ci & (1U << slot))) {

            uint32_t is = port_reg_read(base, port, PORT_IS);
            if (is & (1 << 30)) {
                uint32_t tfd = port_reg_read(base, port, PORT_TFD);
                kprintf("AHCI: Port %d command error (TFD=%08x)\n", port, tfd);
                return -1;
            }
            return 0;
        }

        __asm__ volatile ("pause");
    }

    kprintf("AHCI: Port %d command timeout (slot %d)\n", port, slot);
    return -1;
}

void ahci_port_setup_command(volatile uint8_t *base, int port, int slot,
                              uint64_t cmd_table_phys, uint16_t fis_len_dwords,
                              uint16_t prdt_count, int is_write)
{

    uint32_t clb_low  = port_reg_read(base, port, PORT_CLB);
    uint32_t clb_high = port_reg_read(base, port, PORT_CLBU);
    uint64_t clb_phys = ((uint64_t)clb_high << 32) | clb_low;

    struct ahci_cmd_header *headers =
        (struct ahci_cmd_header *)(clb_phys + KERNEL_VMA);

    struct ahci_cmd_header *hdr = &headers[slot];

    memset(hdr, 0, sizeof(struct ahci_cmd_header));

    hdr->flags = fis_len_dwords & CMD_HDR_CFL_MASK;
    if (is_write) {
        hdr->flags |= CMD_HDR_WRITE;
    }

    hdr->prdtl = prdt_count;

    hdr->ctba  = (uint32_t)(cmd_table_phys & 0xFFFFFFFF);
    hdr->ctbau = (uint32_t)(cmd_table_phys >> 32);
}
