#include <fat32.h>
#include <types.h>
#include <printf.h>
#include <string.h>

struct fat32_fsinfo {
    uint32_t lead_sig;
    uint8_t  reserved1[480];
    uint32_t struct_sig;
    uint32_t free_count;
    uint32_t next_free;
    uint8_t  reserved2[12];
    uint32_t trail_sig;
} __attribute__((packed));

#define FSINFO_LEAD_SIG     0x41615252
#define FSINFO_STRUCT_SIG   0x61417272
#define FSINFO_TRAIL_SIG    0xAA550000

#define FSINFO_UNKNOWN      0xFFFFFFFF

int fsinfo_read(struct fat32_instance *fs, uint32_t *free_count, uint32_t *next_free)
{
    uint8_t buffer[512];

    if (fs->read(fs->device, fs->fs_info_sector, 1, buffer) != 0) {
        return -1;
    }

    struct fat32_fsinfo *info = (struct fat32_fsinfo *)buffer;

    if (info->lead_sig != FSINFO_LEAD_SIG) {
        kprintf("FSInfo: Invalid lead signature (%08x)\n", info->lead_sig);
        return -1;
    }

    if (info->struct_sig != FSINFO_STRUCT_SIG) {
        kprintf("FSInfo: Invalid struct signature (%08x)\n", info->struct_sig);
        return -1;
    }

    if (info->trail_sig != FSINFO_TRAIL_SIG) {
        kprintf("FSInfo: Invalid trail signature (%08x)\n", info->trail_sig);
        return -1;
    }

    if (free_count) *free_count = info->free_count;
    if (next_free)  *next_free  = info->next_free;

    return 0;
}

int fsinfo_write(struct fat32_instance *fs, uint32_t free_count, uint32_t next_free)
{
    uint8_t buffer[512];

    if (fs->read(fs->device, fs->fs_info_sector, 1, buffer) != 0) {
        return -1;
    }

    struct fat32_fsinfo *info = (struct fat32_fsinfo *)buffer;

    if (info->lead_sig != FSINFO_LEAD_SIG ||
        info->struct_sig != FSINFO_STRUCT_SIG) {
        return -1;
    }

    info->free_count = free_count;
    info->next_free  = next_free;

    if (fs->write(fs->device, fs->fs_info_sector, 1, buffer) != 0) {
        return -1;
    }

    return 0;
}

int fsinfo_update_free_count(struct fat32_instance *fs, int32_t delta)
{
    uint32_t free_count, next_free;

    if (fsinfo_read(fs, &free_count, &next_free) != 0) {
        return -1;
    }

    if (free_count == FSINFO_UNKNOWN) {
        return 0;
    }

    if (delta < 0 && (uint32_t)(-delta) > free_count) {
        free_count = 0;
    } else {
        free_count = (uint32_t)((int32_t)free_count + delta);
    }

    return fsinfo_write(fs, free_count, next_free);
}

int fsinfo_set_next_free(struct fat32_instance *fs, uint32_t next_free)
{
    uint32_t free_count, old_next;

    if (fsinfo_read(fs, &free_count, &old_next) != 0) {
        return -1;
    }

    return fsinfo_write(fs, free_count, next_free);
}

uint32_t fsinfo_get_free_count(struct fat32_instance *fs)
{
    uint32_t free_count;
    if (fsinfo_read(fs, &free_count, (void *)0) != 0) {
        return FSINFO_UNKNOWN;
    }
    return free_count;
}

uint32_t fsinfo_get_next_free(struct fat32_instance *fs)
{
    uint32_t next_free;
    if (fsinfo_read(fs, (void *)0, &next_free) != 0) {
        return FSINFO_UNKNOWN;
    }
    return next_free;
}
