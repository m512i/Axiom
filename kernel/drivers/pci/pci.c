#include <pci.h>
#include <types.h>
#include <printf.h>

#define PCI_CONFIG_ADDR     0xCF8
#define PCI_CONFIG_DATA     0xCFC

#define PCI_VENDOR_ID       0x00
#define PCI_DEVICE_ID       0x02
#define PCI_COMMAND         0x04
#define PCI_STATUS          0x06
#define PCI_REVISION        0x08
#define PCI_PROG_IF         0x09
#define PCI_SUBCLASS        0x0A
#define PCI_CLASS           0x0B
#define PCI_CACHE_LINE      0x0C
#define PCI_LATENCY         0x0D
#define PCI_HEADER_TYPE     0x0E
#define PCI_BIST            0x0F
#define PCI_BAR0            0x10
#define PCI_BAR1            0x14
#define PCI_BAR2            0x18
#define PCI_BAR3            0x1C
#define PCI_BAR4            0x20
#define PCI_BAR5            0x24
#define PCI_INTERRUPT_LINE  0x3C
#define PCI_INTERRUPT_PIN   0x3D
#define PCI_SECONDARY_BUS   0x19

#define PCI_CMD_IO          (1 << 0)
#define PCI_CMD_MEMORY      (1 << 1)
#define PCI_CMD_BUS_MASTER  (1 << 2)
#define PCI_CMD_INT_DISABLE (1 << 10)

#define MAX_PCI_DEVICES     256

static inline void outl(uint16_t port, uint32_t val)
{
    __asm__ volatile ("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint32_t inl(uint16_t port)
{
    uint32_t val;
    __asm__ volatile ("inl %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

struct pci_device {
    uint8_t  bus;
    uint8_t  device;
    uint8_t  function;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t  class_code;
    uint8_t  subclass;
    uint8_t  prog_if;
    uint8_t  header_type;
    uint8_t  irq_line;
    uint32_t bar[6];
};

static struct pci_device pci_devices[MAX_PCI_DEVICES];
static uint32_t pci_device_count = 0;

static uint32_t pci_config_address(uint8_t bus, uint8_t device,
                                    uint8_t function, uint8_t offset)
{
    return (1U << 31) |
           ((uint32_t)bus << 16) |
           ((uint32_t)(device & 0x1F) << 11) |
           ((uint32_t)(function & 0x07) << 8) |
           (offset & 0xFC);
}

uint32_t pci_read32(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset)
{
    outl(PCI_CONFIG_ADDR, pci_config_address(bus, device, function, offset));
    return inl(PCI_CONFIG_DATA);
}

void pci_write32(uint8_t bus, uint8_t device, uint8_t function,
                  uint8_t offset, uint32_t value)
{
    outl(PCI_CONFIG_ADDR, pci_config_address(bus, device, function, offset));
    outl(PCI_CONFIG_DATA, value);
}

uint16_t pci_read16(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset)
{
    uint32_t val = pci_read32(bus, dev, func, offset & 0xFC);
    return (uint16_t)(val >> ((offset & 2) * 8));
}

uint8_t pci_read8(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset)
{
    uint32_t val = pci_read32(bus, dev, func, offset & 0xFC);
    return (uint8_t)(val >> ((offset & 3) * 8));
}

void pci_enable_bus_mastering(uint8_t bus, uint8_t dev, uint8_t func)
{
    uint32_t cmd = pci_read32(bus, dev, func, PCI_COMMAND);
    cmd |= PCI_CMD_BUS_MASTER | PCI_CMD_MEMORY | PCI_CMD_IO;
    pci_write32(bus, dev, func, PCI_COMMAND, cmd);
}

uint64_t pci_get_bar(uint8_t bus, uint8_t dev, uint8_t func, int bar_index)
{
    uint8_t offset = PCI_BAR0 + bar_index * 4;
    uint32_t bar_low = pci_read32(bus, dev, func, offset);

    if (bar_low & 1) {

        return bar_low & 0xFFFFFFFC;
    }

    uint64_t addr = bar_low & 0xFFFFFFF0;

    if (((bar_low >> 1) & 3) == 2 && bar_index < 5) {
        uint32_t bar_high = pci_read32(bus, dev, func, offset + 4);
        addr |= ((uint64_t)bar_high << 32);
    }

    return addr;
}

static void pci_scan_function(uint8_t bus, uint8_t device, uint8_t function)
{
    uint16_t vendor = pci_read16(bus, device, function, PCI_VENDOR_ID);
    if (vendor == 0xFFFF) return;

    if (pci_device_count >= MAX_PCI_DEVICES) return;

    struct pci_device *dev = &pci_devices[pci_device_count];

    dev->bus         = bus;
    dev->device      = device;
    dev->function    = function;
    dev->vendor_id   = vendor;
    dev->device_id   = pci_read16(bus, device, function, PCI_DEVICE_ID);
    dev->class_code  = pci_read8(bus, device, function, PCI_CLASS);
    dev->subclass    = pci_read8(bus, device, function, PCI_SUBCLASS);
    dev->prog_if     = pci_read8(bus, device, function, PCI_PROG_IF);
    dev->header_type = pci_read8(bus, device, function, PCI_HEADER_TYPE);
    dev->irq_line    = pci_read8(bus, device, function, PCI_INTERRUPT_LINE);

    for (int i = 0; i < 6; i++) {
        dev->bar[i] = pci_read32(bus, device, function, PCI_BAR0 + i * 4);
    }

    kprintf("PCI: %02x:%02x.%x - %04x:%04x [%02x:%02x] %s\n",
            bus, device, function, dev->vendor_id, dev->device_id,
            dev->class_code, dev->subclass,
            (dev->class_code == 0x01 && dev->subclass == 0x06) ? "AHCI" :
            (dev->class_code == 0x01 && dev->subclass == 0x08) ? "NVMe" :
            (dev->class_code == 0x03) ? "VGA" :
            (dev->class_code == 0x02) ? "Network" : "");

    pci_device_count++;

    if (dev->class_code == 0x06 && dev->subclass == 0x04) {
        uint8_t secondary = pci_read8(bus, device, function, PCI_SECONDARY_BUS);
        pci_scan_bus(secondary);
    }
}

static void pci_scan_device(uint8_t bus, uint8_t device)
{
    uint16_t vendor = pci_read16(bus, device, 0, PCI_VENDOR_ID);
    if (vendor == 0xFFFF) return;

    pci_scan_function(bus, device, 0);

    uint8_t header = pci_read8(bus, device, 0, PCI_HEADER_TYPE);
    if (header & 0x80) {
        for (uint8_t func = 1; func < 8; func++) {
            pci_scan_function(bus, device, func);
        }
    }
}

void pci_scan_bus(uint8_t bus)
{
    for (uint8_t device = 0; device < 32; device++) {
        pci_scan_device(bus, device);
    }
}

void pci_init(void)
{
    pci_device_count = 0;

    kprintf("PCI: Enumerating devices...\n");

    uint8_t header = pci_read8(0, 0, 0, PCI_HEADER_TYPE);
    if (header & 0x80) {

        for (uint8_t func = 0; func < 8; func++) {
            if (pci_read16(0, 0, func, PCI_VENDOR_ID) != 0xFFFF) {
                pci_scan_bus(func);
            }
        }
    } else {
        pci_scan_bus(0);
    }

    kprintf("PCI: Found %u device(s)\n", pci_device_count);
}

struct pci_device *pci_find_device(uint8_t class_code, uint8_t subclass)
{
    for (uint32_t i = 0; i < pci_device_count; i++) {
        if (pci_devices[i].class_code == class_code &&
            pci_devices[i].subclass == subclass) {
            return &pci_devices[i];
        }
    }
    return (struct pci_device *)0;
}

struct pci_device *pci_find_device_by_id(uint16_t vendor, uint16_t device)
{
    for (uint32_t i = 0; i < pci_device_count; i++) {
        if (pci_devices[i].vendor_id == vendor &&
            pci_devices[i].device_id == device) {
            return &pci_devices[i];
        }
    }
    return (struct pci_device *)0;
}

uint32_t pci_get_device_count(void) { return pci_device_count; }

int pci_find_device_bdf(uint8_t class_code, uint8_t subclass,
                         uint8_t *bus_out, uint8_t *dev_out, uint8_t *func_out)
{
    for (uint32_t i = 0; i < pci_device_count; i++) {
        if (pci_devices[i].class_code == class_code &&
            pci_devices[i].subclass == subclass) {
            if (bus_out)  *bus_out  = pci_devices[i].bus;
            if (dev_out)  *dev_out  = pci_devices[i].device;
            if (func_out) *func_out = pci_devices[i].function;
            return 0;
        }
    }
    return -1;
}

int pci_find_device_id_bdf(uint16_t vendor, uint16_t device,
                            uint8_t *bus_out, uint8_t *dev_out, uint8_t *func_out)
{
    for (uint32_t i = 0; i < pci_device_count; i++) {
        if (pci_devices[i].vendor_id == vendor &&
            pci_devices[i].device_id == device) {
            if (bus_out)  *bus_out  = pci_devices[i].bus;
            if (dev_out)  *dev_out  = pci_devices[i].device;
            if (func_out) *func_out = pci_devices[i].function;
            return 0;
        }
    }
    return -1;
}
