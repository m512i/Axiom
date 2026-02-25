#ifndef _AXIOM_PCI_H
#define _AXIOM_PCI_H

#include <types.h>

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

uint32_t pci_read32(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset);
void     pci_write32(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset, uint32_t val);
uint16_t pci_read16(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset);
uint8_t  pci_read8(uint8_t bus, uint8_t dev, uint8_t func, uint8_t offset);

void     pci_init(void);
void     pci_scan_bus(uint8_t bus);
void     pci_enable_bus_mastering(uint8_t bus, uint8_t dev, uint8_t func);
uint64_t pci_get_bar(uint8_t bus, uint8_t dev, uint8_t func, int bar_index);
struct pci_device *pci_find_device(uint8_t class_code, uint8_t subclass);
struct pci_device *pci_find_device_by_id(uint16_t vendor, uint16_t device);
uint32_t pci_get_device_count(void);

int      pcie_init(uint64_t ecam_phys, uint8_t start_bus, uint8_t end_bus);
uint32_t pcie_read32(uint8_t bus, uint8_t dev, uint8_t func, uint16_t offset);
void     pcie_write32(uint8_t bus, uint8_t dev, uint8_t func, uint16_t offset, uint32_t val);
uint16_t pcie_find_capability(uint8_t bus, uint8_t dev, uint8_t func, uint8_t cap_id);
uint16_t pcie_find_ext_capability(uint8_t bus, uint8_t dev, uint8_t func, uint16_t ext_cap_id);

int      msi_enable(uint8_t bus, uint8_t dev, uint8_t func, uint8_t vector, uint8_t dest);
int      msix_enable(uint8_t bus, uint8_t dev, uint8_t func, uint16_t index, uint8_t vector, uint8_t dest);

#endif
