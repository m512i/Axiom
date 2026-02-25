#include <ahci.h>
#include <types.h>
#include <printf.h>

#define HBA_IS          0x08

#define PORT_IS_DHRS    (1U << 0)
#define PORT_IS_PSS     (1U << 1)
#define PORT_IS_DSS     (1U << 2)
#define PORT_IS_SDBS    (1U << 3)
#define PORT_IS_UFS     (1U << 4)
#define PORT_IS_DPS     (1U << 5)
#define PORT_IS_PCS     (1U << 6)
#define PORT_IS_DMPS    (1U << 7)
#define PORT_IS_PRCS    (1U << 22)
#define PORT_IS_IPMS    (1U << 23)
#define PORT_IS_OFS     (1U << 24)
#define PORT_IS_INFS    (1U << 26)
#define PORT_IS_IFS     (1U << 27)
#define PORT_IS_HBDS    (1U << 28)
#define PORT_IS_HBFS    (1U << 29)
#define PORT_IS_TFES    (1U << 30)
#define PORT_IS_CPDS    (1U << 31)

#define PORT_IS_ERROR_MASK  (PORT_IS_IFS | PORT_IS_HBDS | PORT_IS_HBFS | \
                             PORT_IS_TFES | PORT_IS_OFS)

#define PORT_IS_REG     0x10
#define PORT_CI         0x38
#define PORT_TFD        0x20
#define PORT_SERR       0x30

extern volatile uint8_t *ahci_get_mmio_base(void);

static inline uint32_t hba_reg_read(volatile uint8_t *base, uint32_t reg)
{
    return *(volatile uint32_t *)(base + reg);
}

static inline void hba_reg_write(volatile uint8_t *base, uint32_t reg, uint32_t val)
{
    *(volatile uint32_t *)(base + reg) = val;
}

static inline uint32_t port_reg_read(volatile uint8_t *base, int port, uint32_t reg)
{
    return *(volatile uint32_t *)(base + 0x100 + port * 0x80 + reg);
}

static inline void port_reg_write(volatile uint8_t *base, int port,
                                   uint32_t reg, uint32_t val)
{
    *(volatile uint32_t *)(base + 0x100 + port * 0x80 + reg) = val;
}

typedef void (*ahci_completion_cb)(int port, int slot, int error);

static ahci_completion_cb port_callbacks[32] = { 0 };

void ahci_register_callback(int port, ahci_completion_cb callback)
{
    if (port >= 0 && port < 32) {
        port_callbacks[port] = callback;
    }
}

static void ahci_handle_port_interrupt(volatile uint8_t *base, int port)
{
    uint32_t is = port_reg_read(base, port, PORT_IS_REG);

    if (is & PORT_IS_ERROR_MASK) {
        uint32_t tfd  = port_reg_read(base, port, PORT_TFD);
        uint32_t serr = port_reg_read(base, port, PORT_SERR);

        kprintf("AHCI: Port %d error (IS=%08x TFD=%08x SERR=%08x)\n",
                port, is, tfd, serr);

        port_reg_write(base, port, PORT_SERR, serr);

        if (port_callbacks[port]) {
            port_callbacks[port](port, -1, 1);
        }
    }

    if (is & (PORT_IS_DHRS | PORT_IS_SDBS)) {

        uint32_t ci = port_reg_read(base, port, PORT_CI);

        if (port_callbacks[port]) {

            for (int slot = 0; slot < 32; slot++) {
                if (!(ci & (1U << slot))) {

                    port_callbacks[port](port, slot, 0);
                }
            }
        }
    }

    if (is & PORT_IS_PCS) {
        kprintf("AHCI: Port %d hot-plug event\n", port);
    }

    port_reg_write(base, port, PORT_IS_REG, is);
}

void ahci_interrupt_handler(void *frame)
{
    (void)frame;

    volatile uint8_t *base = ahci_get_mmio_base();
    if (!base) return;

    uint32_t global_is = hba_reg_read(base, HBA_IS);

    for (int port = 0; port < 32; port++) {
        if (global_is & (1U << port)) {
            ahci_handle_port_interrupt(base, port);
        }
    }

    hba_reg_write(base, HBA_IS, global_is);
}
