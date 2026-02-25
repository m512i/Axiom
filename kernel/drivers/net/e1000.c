#include <types.h>
#include <printf.h>
#include <string.h>

#define E1000_CTRL      0x0000
#define E1000_STATUS    0x0008
#define E1000_EERD      0x0014
#define E1000_ICR       0x00C0
#define E1000_IMS       0x00D0
#define E1000_IMC       0x00D8
#define E1000_RCTL      0x0100
#define E1000_TCTL      0x0400
#define E1000_RDBAL     0x2800
#define E1000_RDBAH     0x2804
#define E1000_RDLEN     0x2808
#define E1000_RDH       0x2810
#define E1000_RDT       0x2818
#define E1000_TDBAL     0x3800
#define E1000_TDBAH     0x3804
#define E1000_TDLEN     0x3808
#define E1000_TDH       0x3810
#define E1000_TDT       0x3818
#define E1000_RAL       0x5400
#define E1000_RAH       0x5404
#define E1000_MTA       0x5200

#define CTRL_SLU        (1 << 6)
#define CTRL_RST        (1 << 26)

#define RCTL_EN         (1 << 1)
#define RCTL_SBP        (1 << 2)
#define RCTL_UPE        (1 << 3)
#define RCTL_MPE        (1 << 4)
#define RCTL_BAM        (1 << 15)
#define RCTL_BSIZE_2048 (0 << 16)
#define RCTL_SECRC      (1 << 26)

#define TCTL_EN         (1 << 1)
#define TCTL_PSP        (1 << 3)
#define TCTL_CT_SHIFT   4
#define TCTL_COLD_SHIFT 12

#define ICR_TXDW        (1 << 0)
#define ICR_TXQE        (1 << 1)
#define ICR_LSC         (1 << 2)
#define ICR_RXDMT0      (1 << 4)
#define ICR_RXT0        (1 << 7)

#define NUM_RX_DESC     32
#define NUM_TX_DESC     32
#define RX_BUFFER_SIZE  2048

struct e1000_rx_desc {
    uint64_t addr;
    uint16_t length;
    uint16_t checksum;
    uint8_t  status;
    uint8_t  errors;
    uint16_t special;
} __attribute__((packed));

struct e1000_tx_desc {
    uint64_t addr;
    uint16_t length;
    uint8_t  cso;
    uint8_t  cmd;
    uint8_t  status;
    uint8_t  css;
    uint16_t special;
} __attribute__((packed));

#define TX_CMD_EOP      (1 << 0)
#define TX_CMD_IFCS     (1 << 1)
#define TX_CMD_RS       (1 << 3)

#define RX_STATUS_DD    (1 << 0)
#define RX_STATUS_EOP   (1 << 1)

#define TX_STATUS_DD    (1 << 0)

#define PAGE_SIZE       4096ULL
#define KERNEL_VMA      0xFFFFFFFF80000000ULL

extern uint64_t pmm_alloc_frame(void);
extern uint64_t pmm_alloc_frames(uint64_t count);
extern void pmm_free_frame(uint64_t paddr);
extern void register_interrupt_handler(uint8_t vector, void *handler);
extern void ioapic_route_irq(uint8_t irq, uint8_t vector, uint8_t dest,
                              int level, int active_low);
extern void ioapic_unmask_irq(uint8_t irq);
extern void lapic_eoi(void);

static volatile uint32_t *e1000_mmio = (volatile uint32_t *)0;
static uint8_t e1000_mac[6];
static int e1000_initialized = 0;

static volatile struct e1000_rx_desc *rx_descs;
static volatile struct e1000_tx_desc *tx_descs;
static uint64_t rx_desc_phys;
static uint64_t tx_desc_phys;

static uint64_t rx_buffers_phys[NUM_RX_DESC];

static uint16_t rx_cur = 0;
static uint16_t tx_cur = 0;

static volatile uint64_t packets_rx = 0;
static volatile uint64_t packets_tx = 0;
static volatile uint64_t bytes_rx = 0;
static volatile uint64_t bytes_tx = 0;

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t e1000_lock = 0;

static uint32_t e1000_read(uint32_t reg)
{
    return e1000_mmio[reg / 4];
}

static void e1000_write(uint32_t reg, uint32_t val)
{
    e1000_mmio[reg / 4] = val;
}

static uint16_t e1000_read_eeprom(uint8_t addr)
{
    e1000_write(E1000_EERD, (1) | ((uint32_t)addr << 8));

    uint32_t val;
    uint32_t timeout = 1000000;
    do {
        val = e1000_read(E1000_EERD);
        if (--timeout == 0) return 0;
    } while (!(val & (1 << 4)));

    return (uint16_t)(val >> 16);
}

static void e1000_read_mac(void)
{
    uint16_t w;

    w = e1000_read_eeprom(0);
    e1000_mac[0] = (uint8_t)(w & 0xFF);
    e1000_mac[1] = (uint8_t)(w >> 8);

    w = e1000_read_eeprom(1);
    e1000_mac[2] = (uint8_t)(w & 0xFF);
    e1000_mac[3] = (uint8_t)(w >> 8);

    w = e1000_read_eeprom(2);
    e1000_mac[4] = (uint8_t)(w & 0xFF);
    e1000_mac[5] = (uint8_t)(w >> 8);
}

static void e1000_init_rx(void)
{

    rx_desc_phys = pmm_alloc_frame();
    rx_descs = (volatile struct e1000_rx_desc *)(rx_desc_phys + KERNEL_VMA);
    memset((void *)rx_descs, 0, PAGE_SIZE);

    for (int i = 0; i < NUM_RX_DESC; i++) {
        rx_buffers_phys[i] = pmm_alloc_frame();
        rx_descs[i].addr = rx_buffers_phys[i];
        rx_descs[i].status = 0;
    }

    e1000_write(E1000_RDBAL, (uint32_t)(rx_desc_phys & 0xFFFFFFFF));
    e1000_write(E1000_RDBAH, (uint32_t)(rx_desc_phys >> 32));
    e1000_write(E1000_RDLEN, NUM_RX_DESC * sizeof(struct e1000_rx_desc));
    e1000_write(E1000_RDH, 0);
    e1000_write(E1000_RDT, NUM_RX_DESC - 1);

    e1000_write(E1000_RCTL,
                RCTL_EN | RCTL_BAM | RCTL_BSIZE_2048 | RCTL_SECRC);
}

static void e1000_init_tx(void)
{

    tx_desc_phys = pmm_alloc_frame();
    tx_descs = (volatile struct e1000_tx_desc *)(tx_desc_phys + KERNEL_VMA);
    memset((void *)tx_descs, 0, PAGE_SIZE);

    e1000_write(E1000_TDBAL, (uint32_t)(tx_desc_phys & 0xFFFFFFFF));
    e1000_write(E1000_TDBAH, (uint32_t)(tx_desc_phys >> 32));
    e1000_write(E1000_TDLEN, NUM_TX_DESC * sizeof(struct e1000_tx_desc));
    e1000_write(E1000_TDH, 0);
    e1000_write(E1000_TDT, 0);

    e1000_write(E1000_TCTL,
                TCTL_EN | TCTL_PSP |
                (15 << TCTL_CT_SHIFT) |
                (64 << TCTL_COLD_SHIFT));
}

static void e1000_irq_handler(void *frame)
{
    (void)frame;

    uint32_t icr = e1000_read(E1000_ICR);

    if (icr & ICR_RXT0) {

        while (rx_descs[rx_cur].status & RX_STATUS_DD) {
            uint16_t len = rx_descs[rx_cur].length;

            packets_rx++;
            bytes_rx += len;

            rx_descs[rx_cur].status = 0;

            uint16_t old_cur = rx_cur;
            rx_cur = (rx_cur + 1) % NUM_RX_DESC;

            e1000_write(E1000_RDT, old_cur);
        }
    }

    if (icr & ICR_LSC) {
        uint32_t status = e1000_read(E1000_STATUS);
        kprintf("E1000: Link %s\n", (status & 2) ? "up" : "down");
    }

    lapic_eoi();
}

int e1000_send(const void *data, uint16_t length)
{
    if (!e1000_initialized || length > RX_BUFFER_SIZE) return -1;

    spinlock_acquire(&e1000_lock);

    volatile struct e1000_tx_desc *desc = &tx_descs[tx_cur];

    if (desc->addr == 0) {
        desc->addr = pmm_alloc_frame();
        if (desc->addr == 0) {
            spinlock_release(&e1000_lock);
            return -1;
        }
    }

    memcpy((void *)(desc->addr + KERNEL_VMA), data, length);

    desc->length  = length;
    desc->cmd     = TX_CMD_EOP | TX_CMD_IFCS | TX_CMD_RS;
    desc->status  = 0;

    uint16_t old_cur = tx_cur;
    tx_cur = (tx_cur + 1) % NUM_TX_DESC;

    e1000_write(E1000_TDT, tx_cur);

    packets_tx++;
    bytes_tx += length;

    spinlock_release(&e1000_lock);

    uint32_t timeout = 100000;
    while (!(tx_descs[old_cur].status & TX_STATUS_DD) && --timeout) {
        __asm__ volatile ("pause");
    }

    return (timeout > 0) ? 0 : -1;
}

void e1000_get_mac(uint8_t *mac_out)
{
    for (int i = 0; i < 6; i++) {
        mac_out[i] = e1000_mac[i];
    }
}

void e1000_get_stats(uint64_t *rx_pkts, uint64_t *tx_pkts,
                     uint64_t *rx_bytes_out, uint64_t *tx_bytes_out)
{
    if (rx_pkts) *rx_pkts = packets_rx;
    if (tx_pkts) *tx_pkts = packets_tx;
    if (rx_bytes_out) *rx_bytes_out = bytes_rx;
    if (tx_bytes_out) *tx_bytes_out = bytes_tx;
}

int e1000_init(uint64_t bar0_phys, uint8_t irq_line)
{

    e1000_mmio = (volatile uint32_t *)(bar0_phys);

    e1000_write(E1000_CTRL, e1000_read(E1000_CTRL) | CTRL_RST);

    volatile uint32_t timeout = 100000;
    while (timeout--) {
        __asm__ volatile ("pause");
    }

    e1000_write(E1000_IMC, 0xFFFFFFFF);

    e1000_write(E1000_CTRL, e1000_read(E1000_CTRL) | CTRL_SLU);

    for (int i = 0; i < 128; i++) {
        e1000_write(E1000_MTA + i * 4, 0);
    }

    e1000_read_mac();

    e1000_init_rx();
    e1000_init_tx();

    uint8_t vector = 32 + irq_line;
    register_interrupt_handler(vector, (void *)e1000_irq_handler);
    ioapic_route_irq(irq_line, vector, 0, 1, 1);
    ioapic_unmask_irq(irq_line);

    e1000_write(E1000_IMS, ICR_RXT0 | ICR_LSC | ICR_RXDMT0);

    e1000_initialized = 1;

    kprintf("E1000: Initialized (MAC=%02x:%02x:%02x:%02x:%02x:%02x, IRQ%d)\n",
            e1000_mac[0], e1000_mac[1], e1000_mac[2],
            e1000_mac[3], e1000_mac[4], e1000_mac[5], irq_line);

    return 0;
}
