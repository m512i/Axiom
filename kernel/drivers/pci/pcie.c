#include <pci.h>
#include <types.h>
#include <printf.h>

static volatile uint8_t *ecam_base = (volatile uint8_t *)0;
static uint8_t ecam_start_bus = 0;
static uint8_t ecam_end_bus = 0;

extern uint64_t vmm_map_mmio(uint64_t paddr, uint64_t size);

static volatile uint8_t *pcie_config_address(uint8_t bus, uint8_t device,
                                              uint8_t function, uint16_t offset)
{
    uint64_t addr = ((uint64_t)(bus - ecam_start_bus) << 20) |
                    ((uint64_t)(device & 0x1F) << 15) |
                    ((uint64_t)(function & 0x07) << 12) |
                    (offset & 0xFFF);

    return ecam_base + addr;
}

uint32_t pcie_read32(uint8_t bus, uint8_t device, uint8_t function, uint16_t offset)
{
    if (!ecam_base) return 0xFFFFFFFF;
    volatile uint32_t *addr = (volatile uint32_t *)
        pcie_config_address(bus, device, function, offset & 0xFFC);
    return *addr;
}

void pcie_write32(uint8_t bus, uint8_t device, uint8_t function,
                   uint16_t offset, uint32_t value)
{
    if (!ecam_base) return;
    volatile uint32_t *addr = (volatile uint32_t *)
        pcie_config_address(bus, device, function, offset & 0xFFC);
    *addr = value;
}

uint16_t pcie_read16(uint8_t bus, uint8_t dev, uint8_t func, uint16_t offset)
{
    volatile uint16_t *addr = (volatile uint16_t *)
        pcie_config_address(bus, dev, func, offset & 0xFFE);
    return *addr;
}

uint8_t pcie_read8(uint8_t bus, uint8_t dev, uint8_t func, uint16_t offset)
{
    volatile uint8_t *addr = pcie_config_address(bus, dev, func, offset);
    return *addr;
}

uint16_t pcie_find_capability(uint8_t bus, uint8_t dev, uint8_t func,
                               uint8_t cap_id)
{

    uint16_t status = pcie_read16(bus, dev, func, 0x06);
    if (!(status & (1 << 4))) return 0;

    uint8_t cap_ptr = pcie_read8(bus, dev, func, 0x34) & 0xFC;

    while (cap_ptr != 0) {
        uint8_t id = pcie_read8(bus, dev, func, cap_ptr);
        if (id == cap_id) {
            return cap_ptr;
        }
        cap_ptr = pcie_read8(bus, dev, func, cap_ptr + 1) & 0xFC;
    }

    return 0;
}

uint16_t pcie_find_ext_capability(uint8_t bus, uint8_t dev, uint8_t func,
                                   uint16_t ext_cap_id)
{
    if (!ecam_base) return 0;

    uint16_t offset = 0x100;

    while (offset != 0 && offset < 0x1000) {
        uint32_t header = pcie_read32(bus, dev, func, offset);
        uint16_t id = header & 0xFFFF;
        uint16_t next = (header >> 20) & 0xFFC;

        if (id == ext_cap_id) {
            return offset;
        }

        offset = next;
    }

    return 0;
}

int pcie_init(uint64_t ecam_phys, uint8_t start_bus, uint8_t end_bus)
{
    ecam_start_bus = start_bus;
    ecam_end_bus = end_bus;

    uint32_t num_buses = (uint32_t)(end_bus - start_bus + 1);
    uint64_t ecam_size = (uint64_t)num_buses * 32 * 8 * 4096;

    uint64_t vaddr = vmm_map_mmio(ecam_phys, ecam_size);
    if (vaddr == 0) {
        kprintf("PCIe: Failed to map ECAM region\n");
        return -1;
    }

    ecam_base = (volatile uint8_t *)vaddr;

    kprintf("PCIe: ECAM mapped at %016lx (buses %u-%u)\n",
            vaddr, start_bus, end_bus);

    return 0;
}
