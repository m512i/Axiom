#include <block.h>
#include <types.h>
#include <printf.h>
#include <string.h>
#include <log.h>

#define MBR_SIGNATURE       0xAA55
#define MBR_PART_TABLE_OFF  446
#define MBR_PART_ENTRY_SIZE 16
#define MBR_MAX_PARTS       4

#define BLOCK_DEV_PARTITION 3

struct mbr_entry {
    uint8_t  status;
    uint8_t  chs_first[3];
    uint8_t  type;
    uint8_t  chs_last[3];
    uint32_t lba_start;
    uint32_t sector_count;
} __attribute__((packed));

struct partition_data {
    struct block_device *parent;
    uint64_t start_lba;
    uint64_t sector_count;
};

static struct partition_data partitions[MAX_BLOCK_DEVICES];
static int partition_count = 0;

static int partition_read(void *dev_data, uint64_t lba, uint32_t count, void *buffer)
{
    struct partition_data *p = (struct partition_data *)dev_data;
    if (!p || !p->parent) return -1;
    if (lba + count > p->sector_count) return -1;
    return p->parent->read(p->parent->dev_data, p->start_lba + lba, count, buffer);
}

static int partition_write(void *dev_data, uint64_t lba, uint32_t count, const void *buffer)
{
    struct partition_data *p = (struct partition_data *)dev_data;
    if (!p || !p->parent) return -1;
    if (lba + count > p->sector_count) return -1;
    return p->parent->write(p->parent->dev_data, p->start_lba + lba, count, buffer);
}

static int partition_flush(void *dev_data)
{
    struct partition_data *p = (struct partition_data *)dev_data;
    if (!p || !p->parent) return -1;
    if (p->parent->flush) return p->parent->flush(p->parent->dev_data);
    return 0;
}

int partition_scan(struct block_device *dev)
{
    if (!dev) return -1;

    uint8_t mbr[512];
    if (dev->read(dev->dev_data, 0, 1, mbr) != 0) {
        LOG_ERROR("PART", "Failed to read MBR from '%s'", dev->name);
        return -1;
    }

    uint16_t sig = *(uint16_t *)(mbr + 510);
    if (sig != MBR_SIGNATURE) {
        LOG_WARN("PART", "No MBR signature on '%s' (got 0x%04x)", dev->name, sig);
        return 0;
    }

    int found = 0;
    struct mbr_entry *table = (struct mbr_entry *)(mbr + MBR_PART_TABLE_OFF);

    for (int i = 0; i < MBR_MAX_PARTS; i++) {
        if (table[i].type == 0x00) continue;
        if (table[i].sector_count == 0) continue;
        if (partition_count >= MAX_BLOCK_DEVICES) break;

        struct partition_data *pd = &partitions[partition_count];
        pd->parent = dev;
        pd->start_lba = table[i].lba_start;
        pd->sector_count = table[i].sector_count;

        char name[32];
        int nlen = 0;
        const char *dn = dev->name;
        while (*dn && nlen < 26) name[nlen++] = *dn++;
        name[nlen++] = 'p';
        name[nlen++] = '1' + (char)i;
        name[nlen] = '\0';

        int idx = block_register(name, BLOCK_DEV_PARTITION,
                                  dev->sector_size, table[i].sector_count,
                                  pd, partition_read, partition_write,
                                  partition_flush);
        if (idx >= 0) {
            partition_count++;
            found++;
            LOG_OK("PART", "'%s': type=0x%02x, start=%u, size=%u sectors (%lu MB)",
                   name, table[i].type, table[i].lba_start,
                   table[i].sector_count,
                   ((uint64_t)table[i].sector_count * dev->sector_size) / (1024 * 1024));
        }
    }

    if (found == 0) {
        LOG_INFO("PART", "No partitions found on '%s'", dev->name);
    }

    return found;
}

int partition_create_mbr(struct block_device *dev, uint8_t type)
{
    if (!dev) return -1;

    uint8_t mbr[512];
    memset(mbr, 0, 512);

    struct mbr_entry *table = (struct mbr_entry *)(mbr + MBR_PART_TABLE_OFF);

    uint32_t start = 2048;
    uint32_t count = (uint32_t)(dev->total_sectors - start);

    table[0].status = 0x80;
    table[0].type = type;
    table[0].lba_start = start;
    table[0].sector_count = count;

    *(uint16_t *)(mbr + 510) = MBR_SIGNATURE;

    if (dev->write(dev->dev_data, 0, 1, mbr) != 0) {
        LOG_ERROR("PART", "Failed to write MBR to '%s'", dev->name);
        return -1;
    }

    if (dev->flush) dev->flush(dev->dev_data);

    LOG_OK("PART", "Created MBR on '%s': partition type=0x%02x, start=%u, count=%u",
           dev->name, type, start, count);

    return 0;
}
