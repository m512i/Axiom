#include <block.h>
#include <nvme.h>
#include <ahci.h>
#include <pci.h>
#include <types.h>
#include <printf.h>
#include <string.h>
#include <log.h>

#define KERNEL_VMA  0xFFFFFFFF80000000ULL

struct nvme_blk_data {
    uint32_t nsid;
};

static struct nvme_blk_data nvme_ns1_data = { .nsid = 1 };

static int nvme_blk_read(void *dev_data, uint64_t lba, uint32_t count, void *buffer)
{
    struct nvme_blk_data *nd = (struct nvme_blk_data *)dev_data;
    return nvme_io_read_sync(nd->nsid, lba, (uint16_t)count, buffer);
}

static int nvme_blk_write(void *dev_data, uint64_t lba, uint32_t count, const void *buffer)
{
    struct nvme_blk_data *nd = (struct nvme_blk_data *)dev_data;
    return nvme_io_write_sync(nd->nsid, lba, (uint16_t)count, buffer);
}

static int nvme_blk_flush(void *dev_data)
{
    struct nvme_blk_data *nd = (struct nvme_blk_data *)dev_data;
    return nvme_io_flush(nd->nsid);
}

void storage_init(void)
{
    block_init();

    LOG_INFO("STORE", "Scanning for storage controllers...");

    struct pci_device *nvme_dev = pci_find_device(0x01, 0x08);
    if (nvme_dev) {
        LOG_INFO("NVMe", "Found NVMe controller at %02x:%02x.%x",
                 nvme_dev->bus, nvme_dev->device, nvme_dev->function);

        pci_enable_bus_mastering(nvme_dev->bus, nvme_dev->device,
                                 nvme_dev->function);

        uint64_t bar0 = pci_get_bar(nvme_dev->bus, nvme_dev->device,
                                     nvme_dev->function, 0);
        if (bar0 == 0) {
            LOG_ERROR("NVMe", "BAR0 is zero");
        } else {
            LOG_INFO("NVMe", "BAR0 = 0x%lx", bar0);

            if (nvme_init(bar0) == 0) {

                uint32_t ss = nvme_get_sector_size();
                uint64_t ns = nvme_get_namespace_size();

                int idx = block_register("nvme0n1", BLOCK_DEV_NVME,
                                          ss, ns, &nvme_ns1_data,
                                          nvme_blk_read, nvme_blk_write,
                                          nvme_blk_flush);
                if (idx >= 0) {
                    LOG_OK("NVMe", "Registered block device 'nvme0n1' "
                           "(%lu sectors, %u B/sect, %lu MB)",
                           ns, ss, (ns * ss) / (1024 * 1024));
                } else {
                    LOG_ERROR("NVMe", "Failed to register block device");
                }
            } else {
                LOG_ERROR("NVMe", "Controller initialization failed");
            }
        }
    }

    struct pci_device *ahci_dev = pci_find_device(0x01, 0x06);
    if (ahci_dev) {
        LOG_INFO("AHCI", "Found AHCI controller at %02x:%02x.%x",
                 ahci_dev->bus, ahci_dev->device, ahci_dev->function);

        pci_enable_bus_mastering(ahci_dev->bus, ahci_dev->device,
                                  ahci_dev->function);

        uint64_t abar = pci_get_bar(ahci_dev->bus, ahci_dev->device,
                                     ahci_dev->function, 5);
        if (abar == 0) {
            LOG_ERROR("AHCI", "BAR5 (ABAR) is zero");
        } else {
            LOG_INFO("AHCI", "ABAR = 0x%lx", abar);

            int drives = ahci_init(abar);
            if (drives > 0) {
                LOG_OK("AHCI", "Initialized with %d drive(s)", drives);

            } else if (drives == 0) {
                LOG_WARN("AHCI", "No drives detected");
            } else {
                LOG_ERROR("AHCI", "Controller initialization failed");
            }
        }
    }

    if (!nvme_dev && !ahci_dev) {
        LOG_WARN("STORE", "No storage controllers found");
    }

    LOG_INFO("STORE", "%d block device(s) registered", block_count());
}

int block_cache_read(void *device, uint64_t lba, uint32_t count, void *buffer)
{
    struct block_device *dev = (struct block_device *)device;
    if (!dev || !dev->read) return -1;
    return dev->read(dev->dev_data, lba, count, buffer);
}

int block_cache_write(void *device, uint64_t lba, uint32_t count, const void *buffer)
{
    struct block_device *dev = (struct block_device *)device;
    if (!dev || !dev->write) return -1;
    return dev->write(dev->dev_data, lba, count, buffer);
}
