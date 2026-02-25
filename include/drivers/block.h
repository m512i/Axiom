
#ifndef _AXIOM_BLOCK_H
#define _AXIOM_BLOCK_H

#include <types.h>

#define MAX_BLOCK_DEVICES   16

#define BLOCK_DEV_NVME      0
#define BLOCK_DEV_AHCI      1
#define BLOCK_DEV_RAMDISK   2
#define BLOCK_DEV_PARTITION 3

typedef int (*block_read_op)(void *dev_data, uint64_t lba, uint32_t count, void *buffer);
typedef int (*block_write_op)(void *dev_data, uint64_t lba, uint32_t count, const void *buffer);
typedef int (*block_flush_op)(void *dev_data);

struct block_device {
    char         name[32];             /* Device name */
    uint32_t     type;                 /* BLOCK_DEV_NVME, etc. */
    uint32_t     sector_size;          /* Bytes per sector */
    uint64_t     total_sectors;        /* Total sectors on device */
    void        *dev_data;             /* Driver-private data */
    block_read_op  read;
    block_write_op write;
    block_flush_op flush;              /* Flush write cache (may be NULL) */
    int          active;
};

void                 block_init(void);
int                  block_register(const char *name, uint32_t type,
                                    uint32_t sector_size, uint64_t total_sectors,
                                    void *dev_data,
                                    block_read_op read, block_write_op write,
                                    block_flush_op flush);
struct block_device *block_get(int index);
struct block_device *block_find(const char *name);
int                  block_count(void);

int  block_read(struct block_device *dev, uint64_t lba, uint32_t count, void *buffer);
int  block_write(struct block_device *dev, uint64_t lba, uint32_t count, const void *buffer);
int  block_flush(struct block_device *dev);

int  block_cache_read(void *device, uint64_t lba, uint32_t count, void *buffer);
int  block_cache_write(void *device, uint64_t lba, uint32_t count, const void *buffer);

int  partition_scan(struct block_device *dev);
int  partition_create_mbr(struct block_device *dev, uint8_t type);

#endif
