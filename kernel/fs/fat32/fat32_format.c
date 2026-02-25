#include <fat32.h>
#include <types.h>
#include <string.h>
#include <printf.h>

int fat32_format(void *device, block_read_fn read_fn, block_write_fn write_fn,
                  uint64_t total_sectors, uint32_t sector_size)
{
    if (sector_size != 512 || total_sectors < 2048) {
        kprintf("FAT32 format: Invalid parameters (sectors=%lu, ss=%u)\n",
                total_sectors, sector_size);
        return -1;
    }

    uint8_t sector[512];

    uint32_t reserved_sectors = 32;
    uint8_t  sectors_per_cluster = 1;
    uint8_t  num_fats = 2;

    if (total_sectors >= 532480)
        sectors_per_cluster = 8;
    else if (total_sectors >= 32768)
        sectors_per_cluster = 4;
    else if (total_sectors >= 8192)
        sectors_per_cluster = 2;
    else
        sectors_per_cluster = 1;

    uint32_t data_sectors = (uint32_t)total_sectors - reserved_sectors;
    uint32_t total_clusters = data_sectors / sectors_per_cluster;

    uint32_t entries_per_fat_sector = sector_size / 4;
    uint32_t fat_size = (total_clusters + entries_per_fat_sector - 1) / entries_per_fat_sector;

    data_sectors = (uint32_t)total_sectors - reserved_sectors - (num_fats * fat_size);
    total_clusters = data_sectors / sectors_per_cluster;

    uint32_t data_start = reserved_sectors + (num_fats * fat_size);
    uint32_t root_cluster = 2;

    memset(sector, 0, 512);

    sector[0] = 0xEB;
    sector[1] = 0x58;
    sector[2] = 0x90;

    memcpy(sector + 3, "AXIOM   ", 8);

    *(uint16_t *)(sector + 11) = (uint16_t)sector_size;
    sector[13] = sectors_per_cluster;
    *(uint16_t *)(sector + 14) = (uint16_t)reserved_sectors;
    sector[16] = num_fats;
    *(uint16_t *)(sector + 17) = 0;
    *(uint16_t *)(sector + 19) = 0;
    sector[21] = 0xF8;
    *(uint16_t *)(sector + 22) = 0;
    *(uint16_t *)(sector + 24) = 63;
    *(uint16_t *)(sector + 26) = 255;
    *(uint32_t *)(sector + 28) = 0;
    *(uint32_t *)(sector + 32) = (uint32_t)total_sectors;

    *(uint32_t *)(sector + 36) = fat_size;
    *(uint16_t *)(sector + 40) = 0;
    *(uint16_t *)(sector + 42) = 0;
    *(uint32_t *)(sector + 44) = root_cluster;
    *(uint16_t *)(sector + 48) = 1;
    *(uint16_t *)(sector + 50) = 6;
    sector[66] = 0x29;
    *(uint32_t *)(sector + 67) = 0x12345678;
    memcpy(sector + 71, "AXIOM DISK ", 11);
    memcpy(sector + 82, "FAT32   ", 8);

    sector[510] = 0x55;
    sector[511] = 0xAA;

    if (write_fn(device, 0, 1, sector) != 0) return -1;

    memset(sector, 0, 512);
    *(uint32_t *)(sector + 0)   = 0x41615252;
    *(uint32_t *)(sector + 484) = 0x61417272;
    *(uint32_t *)(sector + 488) = total_clusters - 1;
    *(uint32_t *)(sector + 492) = 3;
    *(uint32_t *)(sector + 508) = 0xAA550000;

    if (write_fn(device, 1, 1, sector) != 0) return -1;

    memset(sector, 0, 512);
    for (uint32_t s = 2; s < reserved_sectors; s++) {
        if (write_fn(device, s, 1, sector) != 0) return -1;
    }

    memset(sector, 0, 512);
    *(uint32_t *)(sector + 0)  = 0x0FFFFFF8;
    *(uint32_t *)(sector + 4)  = 0x0FFFFFFF;
    *(uint32_t *)(sector + 8)  = 0x0FFFFFFF;

    for (uint8_t f = 0; f < num_fats; f++) {
        uint32_t fat_start = reserved_sectors + (f * fat_size);

        if (write_fn(device, fat_start, 1, sector) != 0) return -1;

        uint8_t zero[512];
        memset(zero, 0, 512);
        for (uint32_t s = 1; s < fat_size; s++) {
            if (write_fn(device, fat_start + s, 1, zero) != 0) return -1;
        }
    }

    memset(sector, 0, 512);

    struct fat32_dir_entry *vol = (struct fat32_dir_entry *)sector;
    memcpy(vol->name, "AXIOM DI", 8);
    memcpy(vol->ext, "SK ", 3);
    vol->attributes = 0x08;

    uint32_t root_lba = data_start;
    if (write_fn(device, root_lba, 1, sector) != 0) return -1;

    memset(sector, 0, 512);
    for (uint8_t s = 1; s < sectors_per_cluster; s++) {
        if (write_fn(device, root_lba + s, 1, sector) != 0) return -1;
    }

    kprintf("FAT32: Formatted (%lu sectors, %u B/sect, cluster=%u, FAT=%u sectors)\n",
            total_sectors, sector_size, sectors_per_cluster, fat_size);

    return 0;
}
