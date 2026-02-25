#ifndef _AXIOM_FAT32_H
#define _AXIOM_FAT32_H

#include <types.h>

typedef int (*block_read_fn)(void *device, uint64_t lba, uint32_t count, void *buffer);
typedef int (*block_write_fn)(void *device, uint64_t lba, uint32_t count, const void *buffer);

struct fat32_instance {
    void     *device;
    uint32_t bytes_per_sector;
    uint32_t sectors_per_cluster;
    uint32_t bytes_per_cluster;
    uint32_t reserved_sectors;
    uint32_t num_fats;
    uint32_t fat_size;
    uint32_t root_cluster;
    uint32_t total_sectors;
    uint32_t data_start_sector;
    uint32_t total_clusters;
    uint32_t fs_info_sector;
    uint8_t  sector_buffer[512];
    block_read_fn  read;
    block_write_fn write;
};

struct fat32_dir_entry {
    char     name[8];
    char     ext[3];
    uint8_t  attributes;
    uint8_t  nt_reserved;
    uint8_t  creation_time_tenths;
    uint16_t creation_time;
    uint16_t creation_date;
    uint16_t last_access_date;
    uint16_t first_cluster_high;
    uint16_t last_write_time;
    uint16_t last_write_date;
    uint16_t first_cluster_low;
    uint32_t file_size;
} __attribute__((packed));

int      fat32_probe(void *device);
int      fat32_mount(void *device, struct fat32_instance *fs);
void     fat32_set_block_ops(block_read_fn read_fn, block_write_fn write_fn);
uint64_t fat32_cluster_to_lba(struct fat32_instance *fs, uint32_t cluster);
int      fat32_read_cluster(struct fat32_instance *fs, uint32_t cluster, void *buffer);
int      fat32_write_cluster(struct fat32_instance *fs, uint32_t cluster, const void *buffer);

uint32_t fat_read_entry(struct fat32_instance *fs, uint32_t cluster);
int      fat_write_entry(struct fat32_instance *fs, uint32_t cluster, uint32_t value);
int      fat_is_eoc(uint32_t entry);
int      fat_is_free(uint32_t entry);
int      fat_is_bad(uint32_t entry);
uint32_t fat_get_chain_length(struct fat32_instance *fs, uint32_t start_cluster);
uint32_t fat_find_free_cluster(struct fat32_instance *fs, uint32_t hint);
uint32_t fat_alloc_cluster(struct fat32_instance *fs, uint32_t prev, uint32_t hint);
int      fat_free_chain(struct fat32_instance *fs, uint32_t start_cluster);

uint32_t dir_get_start_cluster(const struct fat32_dir_entry *entry);
void     dir_set_start_cluster(struct fat32_dir_entry *entry, uint32_t cluster);
int      dir_find_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                         const char *name, struct fat32_dir_entry *result);
int      dir_enumerate(struct fat32_instance *fs, uint32_t dir_cluster,
                        void (*callback)(const struct fat32_dir_entry *, void *), void *ctx);
int      dir_create_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                           const struct fat32_dir_entry *new_entry);
int      dir_delete_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                           const char *name);
int      dir_update_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                           uint32_t old_cluster, uint32_t new_cluster,
                           uint32_t new_size);

uint32_t fsinfo_get_free_count(struct fat32_instance *fs);
uint32_t fsinfo_get_next_free(struct fat32_instance *fs);
int      fsinfo_set_next_free(struct fat32_instance *fs, uint32_t next_free);

void fat32_register(void);
struct fs_operations *fat32_vfs_get_ops(void);

int fat32_format(void *device, block_read_fn read_fn, block_write_fn write_fn,
                  uint64_t total_sectors, uint32_t sector_size);

#endif
