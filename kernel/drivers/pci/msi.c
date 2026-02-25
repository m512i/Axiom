#include <pci.h>
#include <types.h>
#include <printf.h>

#define PCI_CAP_MSI     0x05
#define PCI_CAP_MSIX    0x11

#define MSI_ADDR_BASE       0xFEE00000
#define MSI_ADDR_DEST_ID(x) ((uint32_t)(x) << 12)
#define MSI_ADDR_REDIR_HINT (1 << 3)
#define MSI_ADDR_DEST_LOG   (1 << 2)

#define MSI_DATA_VECTOR(x)  ((x) & 0xFF)
#define MSI_DATA_FIXED      (0 << 8)
#define MSI_DATA_LOWEST_PRI (1 << 8)
#define MSI_DATA_EDGE       (0 << 15)
#define MSI_DATA_LEVEL      (1 << 15)
#define MSI_DATA_ASSERT     (1 << 14)

#define MSI_CTRL_ENABLE     (1 << 0)
#define MSI_CTRL_64BIT      (1 << 7)
#define MSI_CTRL_PERVECTOR  (1 << 8)

struct msix_entry {
    uint32_t msg_addr_low;
    uint32_t msg_addr_high;
    uint32_t msg_data;
    uint32_t vector_ctrl;
} __attribute__((packed));

extern uint16_t pcie_find_capability(uint8_t bus, uint8_t dev, uint8_t func,
                                      uint8_t cap_id);
extern uint32_t pci_read32(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset);
extern void pci_write32(uint8_t bus, uint8_t dev, uint8_t func,
                         uint8_t offset, uint32_t value);
extern uint64_t pci_get_bar(uint8_t bus, uint8_t dev, uint8_t func, int bar);
extern uint64_t vmm_map_mmio(uint64_t paddr, uint64_t size);

int msi_enable(uint8_t bus, uint8_t dev, uint8_t func,
               uint8_t vector, uint8_t dest_apic_id)
{

    uint16_t cap_offset = pcie_find_capability(bus, dev, func, PCI_CAP_MSI);
    if (cap_offset == 0) {
        kprintf("MSI: Device %02x:%02x.%x does not support MSI\n",
                bus, dev, func);
        return -1;
    }

    uint32_t msi_ctrl_word = pci_read32(bus, dev, func, cap_offset);
    uint16_t msi_ctrl = (uint16_t)(msi_ctrl_word >> 16);

    int is_64bit = (msi_ctrl & MSI_CTRL_64BIT) != 0;

    uint32_t msg_addr = MSI_ADDR_BASE | MSI_ADDR_DEST_ID(dest_apic_id);

    uint32_t msg_data = MSI_DATA_VECTOR(vector) | MSI_DATA_FIXED | MSI_DATA_EDGE;

    pci_write32(bus, dev, func, cap_offset + 4, msg_addr);

    if (is_64bit) {

        pci_write32(bus, dev, func, cap_offset + 8, 0);
        pci_write32(bus, dev, func, cap_offset + 12, msg_data);
    } else {

        pci_write32(bus, dev, func, cap_offset + 8, msg_data);
    }

    msi_ctrl &= ~(0x70);
    msi_ctrl |= MSI_CTRL_ENABLE;
    msi_ctrl_word = (msi_ctrl_word & 0x0000FFFF) | ((uint32_t)msi_ctrl << 16);
    pci_write32(bus, dev, func, cap_offset, msi_ctrl_word);

    kprintf("MSI: Enabled for %02x:%02x.%x (vector=%u, dest=%u)\n",
            bus, dev, func, vector, dest_apic_id);

    return 0;
}

int msix_enable(uint8_t bus, uint8_t dev, uint8_t func,
                uint16_t index, uint8_t vector, uint8_t dest_apic_id)
{

    uint16_t cap_offset = pcie_find_capability(bus, dev, func, PCI_CAP_MSIX);
    if (cap_offset == 0) {
        kprintf("MSI-X: Device %02x:%02x.%x does not support MSI-X\n",
                bus, dev, func);
        return -1;
    }

    uint32_t msix_ctrl_word = pci_read32(bus, dev, func, cap_offset);
    uint16_t msix_ctrl = (uint16_t)(msix_ctrl_word >> 16);
    uint16_t table_size = (msix_ctrl & 0x7FF) + 1;

    if (index >= table_size) {
        kprintf("MSI-X: Index %u exceeds table size %u\n", index, table_size);
        return -1;
    }

    uint32_t table_offset_reg = pci_read32(bus, dev, func, cap_offset + 4);
    int table_bar = table_offset_reg & 0x07;
    uint32_t table_offset = table_offset_reg & 0xFFFFFFF8;

    uint64_t bar_addr = pci_get_bar(bus, dev, func, table_bar);
    uint64_t table_phys = bar_addr + table_offset;
    uint64_t table_vaddr = vmm_map_mmio(table_phys,
                                         table_size * sizeof(struct msix_entry));
    if (table_vaddr == 0) return -1;

    volatile struct msix_entry *entries = (volatile struct msix_entry *)table_vaddr;

    entries[index].msg_addr_low  = MSI_ADDR_BASE | MSI_ADDR_DEST_ID(dest_apic_id);
    entries[index].msg_addr_high = 0;
    entries[index].msg_data      = MSI_DATA_VECTOR(vector) | MSI_DATA_FIXED;
    entries[index].vector_ctrl   = 0;

    msix_ctrl |= (1 << 15);
    msix_ctrl &= ~(1 << 14);
    msix_ctrl_word = (msix_ctrl_word & 0x0000FFFF) | ((uint32_t)msix_ctrl << 16);
    pci_write32(bus, dev, func, cap_offset, msix_ctrl_word);

    kprintf("MSI-X: Enabled entry %u for %02x:%02x.%x (vector=%u)\n",
            index, bus, dev, func, vector);

    return 0;
}
