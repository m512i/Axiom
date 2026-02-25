#include <ahci.h>
#include <pci.h>
#include <mm.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define HBA_CAP         0x00
#define HBA_GHC         0x04
#define HBA_IS          0x08
#define HBA_PI          0x0C
#define HBA_VS          0x10
#define HBA_CAP2        0x24
#define HBA_BOHC        0x28

#define GHC_HR          (1U << 0)
#define GHC_IE          (1U << 1)
#define GHC_AE          (1U << 31)

#define PORT_CLB        0x00
#define PORT_CLBU       0x04
#define PORT_FB         0x08
#define PORT_FBU        0x0C
#define PORT_IS         0x10
#define PORT_IE         0x14
#define PORT_CMD        0x18
#define PORT_TFD        0x20
#define PORT_SIG        0x24
#define PORT_SSTS       0x28
#define PORT_SCTL       0x2C
#define PORT_SERR       0x30
#define PORT_SACT       0x34
#define PORT_CI         0x38

#define PORT_CMD_ST     (1U << 0)
#define PORT_CMD_FRE    (1U << 4)
#define PORT_CMD_FR     (1U << 14)
#define PORT_CMD_CR     (1U << 15)

#define SATA_SIG_ATA    0x00000101
#define SATA_SIG_ATAPI  0xEB140101
#define SATA_SIG_SEMB   0xC33C0101
#define SATA_SIG_PM     0x96690101

#define SSTS_DET_MASK   0x0F
#define SSTS_DET_PRESENT 0x03
#define SSTS_IPM_MASK   0x0F00
#define SSTS_IPM_ACTIVE 0x0100

#define AHCI_MAX_PORTS  32

struct ahci_controller {
    volatile uint8_t *mmio_base;
    uint32_t ports_implemented;
    uint32_t num_ports;
    uint32_t num_cmd_slots;
    uint32_t version;
};

static struct ahci_controller hba;

extern uint64_t vmm_map_mmio(uint64_t paddr, uint64_t size);
extern uint64_t pmm_alloc_frame(void);
extern void register_interrupt_handler(uint8_t vector, void *handler);

static inline uint32_t hba_read(uint32_t offset)
{
    return *(volatile uint32_t *)(hba.mmio_base + offset);
}

static inline void hba_write(uint32_t offset, uint32_t value)
{
    *(volatile uint32_t *)(hba.mmio_base + offset) = value;
}

static inline uint32_t port_read(int port, uint32_t offset)
{
    uint32_t port_base = 0x100 + port * 0x80;
    return *(volatile uint32_t *)(hba.mmio_base + port_base + offset);
}

static inline void port_write(int port, uint32_t offset, uint32_t value)
{
    uint32_t port_base = 0x100 + port * 0x80;
    *(volatile uint32_t *)(hba.mmio_base + port_base + offset) = value;
}

static void ahci_port_stop(int port)
{
    uint32_t cmd = port_read(port, PORT_CMD);

    cmd &= ~PORT_CMD_ST;
    port_write(port, PORT_CMD, cmd);

    while (port_read(port, PORT_CMD) & PORT_CMD_CR) {
        __asm__ volatile ("pause");
    }

    cmd = port_read(port, PORT_CMD);
    cmd &= ~PORT_CMD_FRE;
    port_write(port, PORT_CMD, cmd);

    while (port_read(port, PORT_CMD) & PORT_CMD_FR) {
        __asm__ volatile ("pause");
    }
}

static void ahci_port_start(int port)
{

    while (port_read(port, PORT_CMD) & PORT_CMD_CR) {
        __asm__ volatile ("pause");
    }

    uint32_t cmd = port_read(port, PORT_CMD);
    cmd |= PORT_CMD_FRE;
    cmd |= PORT_CMD_ST;
    port_write(port, PORT_CMD, cmd);
}

static int ahci_check_port_type(int port)
{
    uint32_t ssts = port_read(port, PORT_SSTS);

    uint8_t det = ssts & SSTS_DET_MASK;
    uint8_t ipm = (ssts >> 8) & 0x0F;

    if (det != 3) return -1;
    if (ipm != 1) return -1;

    uint32_t sig = port_read(port, PORT_SIG);

    switch (sig) {
        case SATA_SIG_ATA:   return 0;
        case SATA_SIG_ATAPI: return 1;
        case SATA_SIG_SEMB:  return 2;
        case SATA_SIG_PM:    return 3;
        default:             return -1;
    }
}

static int ahci_port_init(int port)
{
    ahci_port_stop(port);

    uint64_t clb_phys = pmm_alloc_frame();
    if (clb_phys == 0) return -1;
    memset((void *)(clb_phys + 0xFFFFFFFF80000000ULL), 0, 4096);

    port_write(port, PORT_CLB,  (uint32_t)(clb_phys & 0xFFFFFFFF));
    port_write(port, PORT_CLBU, (uint32_t)(clb_phys >> 32));

    uint64_t fb_phys = pmm_alloc_frame();
    if (fb_phys == 0) return -1;
    memset((void *)(fb_phys + 0xFFFFFFFF80000000ULL), 0, 4096);

    port_write(port, PORT_FB,  (uint32_t)(fb_phys & 0xFFFFFFFF));
    port_write(port, PORT_FBU, (uint32_t)(fb_phys >> 32));

    port_write(port, PORT_IS, 0xFFFFFFFF);

    port_write(port, PORT_IE, 0x7DC000FF);

    port_write(port, PORT_SERR, 0xFFFFFFFF);

    ahci_port_start(port);

    return 0;
}

int ahci_init(uint64_t abar_phys)
{

    uint64_t mmio_vaddr = vmm_map_mmio(abar_phys, 0x2000);
    if (mmio_vaddr == 0) {
        kprintf("AHCI: Failed to map MMIO\n");
        return -1;
    }

    hba.mmio_base = (volatile uint8_t *)mmio_vaddr;

    uint32_t ghc = hba_read(HBA_GHC);
    ghc |= GHC_AE;
    hba_write(HBA_GHC, ghc);

    uint32_t cap = hba_read(HBA_CAP);
    hba.num_ports     = (cap & 0x1F) + 1;
    hba.num_cmd_slots = ((cap >> 8) & 0x1F) + 1;
    hba.ports_implemented = hba_read(HBA_PI);
    hba.version = hba_read(HBA_VS);

    kprintf("AHCI: Version %x.%x, %u ports, %u cmd slots\n",
            (hba.version >> 16) & 0xFFFF, hba.version & 0xFFFF,
            hba.num_ports, hba.num_cmd_slots);

    int drives_found = 0;
    for (int i = 0; i < AHCI_MAX_PORTS; i++) {
        if (!(hba.ports_implemented & (1U << i))) continue;

        int type = ahci_check_port_type(i);
        if (type == 0) {
            kprintf("AHCI: Port %d - SATA drive detected\n", i);
            if (ahci_port_init(i) == 0) {
                drives_found++;
            }
        } else if (type == 1) {
            kprintf("AHCI: Port %d - ATAPI device detected\n", i);
        }
    }

    ghc = hba_read(HBA_GHC);
    ghc |= GHC_IE;
    hba_write(HBA_GHC, ghc);

    kprintf("AHCI: %d drive(s) initialized\n", drives_found);
    return drives_found;
}

volatile uint8_t *ahci_get_mmio_base(void)
{
    return hba.mmio_base;
}
