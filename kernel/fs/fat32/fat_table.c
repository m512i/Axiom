#include <fat32.h>
#include <types.h>
#include <string.h>

#define FAT_ENTRY_MASK  0x0FFFFFFF
#define FAT_EOC         0x0FFFFFF8
#define FAT_BAD         0x0FFFFFF7
#define FAT_FREE        0x00000000

uint32_t fat_read_entry(struct fat32_instance *fs, uint32_t cluster)
{

    uint32_t fat_offset = cluster * 4;
    uint32_t fat_sector = fs->reserved_sectors + (fat_offset / fs->bytes_per_sector);
    uint32_t entry_offset = fat_offset % fs->bytes_per_sector;

    uint8_t buffer[512];
    if (fs->read(fs->device, fat_sector, 1, buffer) != 0) {
        return FAT_EOC;
    }

    uint32_t entry = *(uint32_t *)&buffer[entry_offset];
    return entry & FAT_ENTRY_MASK;
}

int fat_write_entry(struct fat32_instance *fs, uint32_t cluster, uint32_t value)
{
    uint32_t fat_offset = cluster * 4;
    uint32_t fat_sector = fs->reserved_sectors + (fat_offset / fs->bytes_per_sector);
    uint32_t entry_offset = fat_offset % fs->bytes_per_sector;

    uint8_t buffer[512];

    for (uint32_t fat = 0; fat < fs->num_fats; fat++) {
        uint32_t sector = fat_sector + (fat * fs->fat_size);

        if (fs->read(fs->device, sector, 1, buffer) != 0) {
            return -1;
        }

        uint32_t *entry = (uint32_t *)&buffer[entry_offset];
        *entry = (*entry & 0xF0000000) | (value & FAT_ENTRY_MASK);

        if (fs->write(fs->device, sector, 1, buffer) != 0) {
            return -1;
        }
    }

    return 0;
}

int fat_is_eoc(uint32_t entry)
{
    return (entry & FAT_ENTRY_MASK) >= FAT_EOC;
}

int fat_is_free(uint32_t entry)
{
    return (entry & FAT_ENTRY_MASK) == FAT_FREE;
}

int fat_is_bad(uint32_t entry)
{
    return (entry & FAT_ENTRY_MASK) == FAT_BAD;
}

uint32_t fat_get_chain_length(struct fat32_instance *fs, uint32_t start_cluster)
{
    uint32_t count = 0;
    uint32_t cluster = start_cluster;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        count++;
        cluster = fat_read_entry(fs, cluster);

        if (count > fs->total_clusters) break;
    }

    return count;
}

uint32_t fat_find_free_cluster(struct fat32_instance *fs, uint32_t hint)
{

    for (uint32_t i = hint; i < fs->total_clusters + 2; i++) {
        uint32_t entry = fat_read_entry(fs, i);
        if (fat_is_free(entry)) {
            return i;
        }
    }

    for (uint32_t i = 2; i < hint; i++) {
        uint32_t entry = fat_read_entry(fs, i);
        if (fat_is_free(entry)) {
            return i;
        }
    }

    return 0;
}

uint32_t fat_alloc_cluster(struct fat32_instance *fs, uint32_t prev_cluster,
                            uint32_t hint)
{
    uint32_t new_cluster = fat_find_free_cluster(fs, hint);
    if (new_cluster == 0) return 0;

    fat_write_entry(fs, new_cluster, FAT_EOC);

    if (prev_cluster >= 2) {
        fat_write_entry(fs, prev_cluster, new_cluster);
    }

    return new_cluster;
}

int fat_free_chain(struct fat32_instance *fs, uint32_t start_cluster)
{
    uint32_t cluster = start_cluster;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        uint32_t next = fat_read_entry(fs, cluster);
        fat_write_entry(fs, cluster, FAT_FREE);
        cluster = next;
    }

    return 0;
}
