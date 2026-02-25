#include <fat32.h>
#include <vfs.h>
#include <types.h>
#include <printf.h>
#include <string.h>

struct fat32_bpb {
    uint8_t  jmp_boot[3];
    char     oem_name[8];
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  num_fats;
    uint16_t root_entry_count;
    uint16_t total_sectors_16;
    uint8_t  media_type;
    uint16_t fat_size_16;
    uint16_t sectors_per_track;
    uint16_t num_heads;
    uint32_t hidden_sectors;
    uint32_t total_sectors_32;

    uint32_t fat_size_32;
    uint16_t ext_flags;
    uint16_t fs_version;
    uint32_t root_cluster;
    uint16_t fs_info_sector;
    uint16_t backup_boot_sector;
    uint8_t  reserved[12];
    uint8_t  drive_number;
    uint8_t  reserved1;
    uint8_t  boot_signature;
    uint32_t volume_serial;
    char     volume_label[11];
    char     fs_type[8];
} __attribute__((packed));

block_read_fn  dev_read  = (block_read_fn)0;
block_write_fn dev_write = (block_write_fn)0;

uint64_t fat32_cluster_to_lba(struct fat32_instance *fs, uint32_t cluster)
{
    return fs->data_start_sector + (uint64_t)(cluster - 2) * fs->sectors_per_cluster;
}

int fat32_probe(void *device)
{
    uint8_t buffer[512];

    if (!dev_read) return -1;
    if (dev_read(device, 0, 1, buffer) != 0) return -1;

    struct fat32_bpb *bpb = (struct fat32_bpb *)buffer;

    if (bpb->jmp_boot[0] != 0xEB && bpb->jmp_boot[0] != 0xE9) return -1;

    if (bpb->bytes_per_sector != 512 && bpb->bytes_per_sector != 1024 &&
        bpb->bytes_per_sector != 2048 && bpb->bytes_per_sector != 4096) return -1;

    if (bpb->root_entry_count != 0) return -1;
    if (bpb->fat_size_16 != 0) return -1;
    if (bpb->fat_size_32 == 0) return -1;

    return 0;
}

int fat32_mount(void *device, struct fat32_instance *fs)
{
    fs->device = device;
    fs->read   = dev_read;
    fs->write  = dev_write;

    if (fs->read(device, 0, 1, fs->sector_buffer) != 0) {
        kprintf("FAT32: Failed to read boot sector\n");
        return -1;
    }

    struct fat32_bpb *bpb = (struct fat32_bpb *)fs->sector_buffer;

    fs->bytes_per_sector    = bpb->bytes_per_sector;
    fs->sectors_per_cluster = bpb->sectors_per_cluster;
    fs->bytes_per_cluster   = fs->bytes_per_sector * fs->sectors_per_cluster;
    fs->reserved_sectors    = bpb->reserved_sectors;
    fs->num_fats            = bpb->num_fats;
    fs->fat_size            = bpb->fat_size_32;
    fs->root_cluster        = bpb->root_cluster;
    fs->fs_info_sector      = bpb->fs_info_sector;

    fs->total_sectors = bpb->total_sectors_32;
    if (fs->total_sectors == 0) {
        fs->total_sectors = bpb->total_sectors_16;
    }

    fs->data_start_sector = fs->reserved_sectors + (fs->num_fats * fs->fat_size);

    uint32_t data_sectors = fs->total_sectors - fs->data_start_sector;
    fs->total_clusters = data_sectors / fs->sectors_per_cluster;

    char label[12];
    memcpy(label, bpb->volume_label, 11);
    label[11] = '\0';

    kprintf("FAT32: Mounted volume '%s'\n", label);
    kprintf("  Sectors/cluster: %u, Bytes/sector: %u\n",
            fs->sectors_per_cluster, fs->bytes_per_sector);
    kprintf("  FATs: %u, FAT size: %u sectors\n",
            fs->num_fats, fs->fat_size);
    kprintf("  Root cluster: %u, Data start: %u\n",
            fs->root_cluster, fs->data_start_sector);
    kprintf("  Total clusters: %u (%u MB)\n",
            fs->total_clusters,
            (fs->total_clusters * fs->bytes_per_cluster) / (1024 * 1024));

    return 0;
}

void fat32_set_block_ops(block_read_fn read_fn, block_write_fn write_fn)
{
    dev_read  = read_fn;
    dev_write = write_fn;
}

int fat32_read_cluster(struct fat32_instance *fs, uint32_t cluster, void *buffer)
{
    uint64_t lba = fat32_cluster_to_lba(fs, cluster);
    return fs->read(fs->device, lba, fs->sectors_per_cluster, buffer);
}

int fat32_write_cluster(struct fat32_instance *fs, uint32_t cluster,
                         const void *buffer)
{
    uint64_t lba = fat32_cluster_to_lba(fs, cluster);
    return fs->write(fs->device, lba, fs->sectors_per_cluster, buffer);
}
