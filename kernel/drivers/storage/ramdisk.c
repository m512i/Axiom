#include <block.h>
#include <types.h>
#include <printf.h>
#include <string.h>
#include <mm.h>
#include <log.h>

struct ramdisk {
    uint8_t  *data;
    uint64_t  size;
    uint32_t  sector_size;
    uint64_t  total_sectors;
};

#define MAX_RAMDISKS   4
static struct ramdisk ramdisks[MAX_RAMDISKS];
static int ramdisk_count = 0;

static int ramdisk_read(void *dev_data, uint64_t lba, uint32_t count, void *buffer)
{
    struct ramdisk *rd = (struct ramdisk *)dev_data;
    if (!rd || !rd->data) return -1;

    uint64_t offset = lba * rd->sector_size;
    uint64_t bytes  = (uint64_t)count * rd->sector_size;

    if (offset + bytes > rd->size) return -1;

    memcpy(buffer, rd->data + offset, bytes);
    return 0;
}

static int ramdisk_write(void *dev_data, uint64_t lba, uint32_t count, const void *buffer)
{
    struct ramdisk *rd = (struct ramdisk *)dev_data;
    if (!rd || !rd->data) return -1;

    uint64_t offset = lba * rd->sector_size;
    uint64_t bytes  = (uint64_t)count * rd->sector_size;

    if (offset + bytes > rd->size) return -1;

    memcpy(rd->data + offset, buffer, bytes);
    return 0;
}

static int ramdisk_flush(void *dev_data)
{
    (void)dev_data;
    return 0;
}

struct ramdisk *ramdisk_create(uint64_t size_bytes, uint32_t sector_size)
{
    if (ramdisk_count >= MAX_RAMDISKS) return (void *)0;
    if (sector_size == 0 || size_bytes == 0) return (void *)0;

    struct ramdisk *rd = &ramdisks[ramdisk_count];

    rd->data = (uint8_t *)kmalloc(size_bytes);
    if (!rd->data) {
        LOG_ERROR("RMDSK", "Failed to allocate %lu bytes for RAM disk", size_bytes);
        return (void *)0;
    }

    memset(rd->data, 0, size_bytes);
    rd->size = size_bytes;
    rd->sector_size = sector_size;
    rd->total_sectors = size_bytes / sector_size;

    char name[32];
    name[0] = 'r'; name[1] = 'a'; name[2] = 'm';
    name[3] = '0' + (char)ramdisk_count;
    name[4] = '\0';

    int idx = block_register(name, BLOCK_DEV_RAMDISK,
                              sector_size, rd->total_sectors,
                              rd, ramdisk_read, ramdisk_write, ramdisk_flush);
    if (idx < 0) {
        kfree(rd->data);
        rd->data = (void *)0;
        return (void *)0;
    }

    ramdisk_count++;

    LOG_OK("RMDSK", "Created '%s' (%lu KB, %lu sectors, %u B/sect)",
           name, size_bytes / 1024, rd->total_sectors, sector_size);

    return rd;
}

void *ramdisk_get_data(struct ramdisk *rd)
{
    return rd ? rd->data : (void *)0;
}

uint64_t ramdisk_get_size(struct ramdisk *rd)
{
    return rd ? rd->size : 0;
}
