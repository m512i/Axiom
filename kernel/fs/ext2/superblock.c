#include <ext2.h>
#include <types.h>
#include <printf.h>
#include <string.h>

extern int ext2_read_block(struct ext2_instance *fs, uint32_t block, void *buffer);
extern int ext2_write_block(struct ext2_instance *fs, uint32_t block, const void *buffer);

int superblock_read(struct ext2_instance *fs, struct ext2_superblock *sb)
{
    uint8_t buffer[1024];

    if (fs->read(fs->device, 2, 2, buffer) != 0) {
        return -1;
    }

    memcpy(sb, buffer, sizeof(struct ext2_superblock));
    return 0;
}

int superblock_write(struct ext2_instance *fs, const struct ext2_superblock *sb)
{
    uint8_t buffer[1024];

    if (fs->read(fs->device, 2, 2, buffer) != 0) {
        return -1;
    }

    memcpy(buffer, sb, sizeof(struct ext2_superblock));

    if (fs->write(fs->device, 2, 2, buffer) != 0) {
        return -1;
    }

    return 0;
}

static int is_power_of(uint32_t n, uint32_t base)
{
    if (n == 0) return 0;
    while (n > 1) {
        if (n % base != 0) return 0;
        n /= base;
    }
    return 1;
}

int superblock_has_backup(uint32_t group)
{
    if (group == 0 || group == 1) return 1;
    if (is_power_of(group, 3)) return 1;
    if (is_power_of(group, 5)) return 1;
    if (is_power_of(group, 7)) return 1;
    return 0;
}

int superblock_write_backups(struct ext2_instance *fs, const struct ext2_superblock *sb)
{
    uint8_t buffer[1024];
    memcpy(buffer, sb, sizeof(struct ext2_superblock));

    for (uint32_t group = 1; group < fs->block_group_count; group++) {
        if (!superblock_has_backup(group)) continue;

        uint32_t block = group * fs->blocks_per_group + fs->first_data_block;
        uint64_t lba = (uint64_t)block * fs->sectors_per_block;

        if (fs->block_size == 1024) {
            lba += 2;
        }

        if (fs->write(fs->device, lba, 2, buffer) != 0) {
            kprintf("Ext2: Failed to write backup superblock to group %u\n", group);
        }
    }

    return 0;
}

int superblock_update_free_blocks(struct ext2_instance *fs, int32_t delta)
{
    struct ext2_superblock sb;

    if (superblock_read(fs, &sb) != 0) return -1;

    if (delta < 0 && (uint32_t)(-delta) > sb.s_free_blocks_count) {
        sb.s_free_blocks_count = 0;
    } else {
        sb.s_free_blocks_count = (uint32_t)((int32_t)sb.s_free_blocks_count + delta);
    }

    fs->free_blocks = sb.s_free_blocks_count;

    return superblock_write(fs, &sb);
}

int superblock_update_free_inodes(struct ext2_instance *fs, int32_t delta)
{
    struct ext2_superblock sb;

    if (superblock_read(fs, &sb) != 0) return -1;

    if (delta < 0 && (uint32_t)(-delta) > sb.s_free_inodes_count) {
        sb.s_free_inodes_count = 0;
    } else {
        sb.s_free_inodes_count = (uint32_t)((int32_t)sb.s_free_inodes_count + delta);
    }

    fs->free_inodes = sb.s_free_inodes_count;

    return superblock_write(fs, &sb);
}

int superblock_mark_dirty(struct ext2_instance *fs)
{
    struct ext2_superblock sb;
    if (superblock_read(fs, &sb) != 0) return -1;
    sb.s_state = 2;
    return superblock_write(fs, &sb);
}

int superblock_mark_clean(struct ext2_instance *fs)
{
    struct ext2_superblock sb;
    if (superblock_read(fs, &sb) != 0) return -1;
    sb.s_state = 1;
    return superblock_write(fs, &sb);
}
