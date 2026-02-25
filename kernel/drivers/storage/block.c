#include <block.h>
#include <types.h>
#include <printf.h>
#include <string.h>

static struct block_device devices[MAX_BLOCK_DEVICES];
static int device_count = 0;

void block_init(void)
{
    memset(devices, 0, sizeof(devices));
    device_count = 0;
}

int block_register(const char *name, uint32_t type,
                    uint32_t sector_size, uint64_t total_sectors,
                    void *dev_data,
                    block_read_op read, block_write_op write,
                    block_flush_op flush)
{
    if (device_count >= MAX_BLOCK_DEVICES) return -1;
    if (!read || !write) return -1;

    struct block_device *dev = &devices[device_count];

    strncpy(dev->name, name, 31);
    dev->name[31] = '\0';
    dev->type = type;
    dev->sector_size = sector_size;
    dev->total_sectors = total_sectors;
    dev->dev_data = dev_data;
    dev->read = read;
    dev->write = write;
    dev->flush = flush;
    dev->active = 1;

    int idx = device_count++;
    return idx;
}

struct block_device *block_get(int index)
{
    if (index < 0 || index >= device_count) return (void *)0;
    if (!devices[index].active) return (void *)0;
    return &devices[index];
}

struct block_device *block_find(const char *name)
{
    for (int i = 0; i < device_count; i++) {
        if (devices[i].active && strcmp(devices[i].name, name) == 0) {
            return &devices[i];
        }
    }
    return (void *)0;
}

int block_count(void)
{
    return device_count;
}

int block_read(struct block_device *dev, uint64_t lba, uint32_t count, void *buffer)
{
    if (!dev || !dev->read) return -1;
    return dev->read(dev->dev_data, lba, count, buffer);
}

int block_write(struct block_device *dev, uint64_t lba, uint32_t count, const void *buffer)
{
    if (!dev || !dev->write) return -1;
    return dev->write(dev->dev_data, lba, count, buffer);
}

int block_flush(struct block_device *dev)
{
    if (!dev) return -1;
    if (!dev->flush) return 0;
    return dev->flush(dev->dev_data);
}
