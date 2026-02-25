#include <ext2.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define SUPERBLOCK_OFFSET   1024
#define SUPERBLOCK_SIZE     1024

#define EXT2_VALID_FS       1
#define EXT2_ERROR_FS       2

int ext2_read_block(struct ext2_instance *fs, uint32_t block, void *buffer)
{
    uint64_t lba = (uint64_t)block * fs->sectors_per_block;
    return fs->read(fs->device, lba, fs->sectors_per_block, buffer);
}

int ext2_write_block(struct ext2_instance *fs, uint32_t block, const void *buffer)
{
    uint64_t lba = (uint64_t)block * fs->sectors_per_block;
    return fs->write(fs->device, lba, fs->sectors_per_block, buffer);
}

int ext2_probe(void *device, block_read_fn read_fn)
{
    uint8_t buffer[1024];

    if (read_fn(device, 2, 2, buffer) != 0) return -1;

    struct ext2_superblock *sb = (struct ext2_superblock *)buffer;

    if (sb->s_magic != EXT2_MAGIC) return -1;

    return 0;
}

int ext2_mount(void *device, struct ext2_instance *fs,
               block_read_fn read_fn, block_write_fn write_fn)
{
    fs->device = device;
    fs->read   = read_fn;
    fs->write  = write_fn;

    uint8_t sb_buffer[1024];
    if (read_fn(device, 2, 2, sb_buffer) != 0) {
        kprintf("Ext2: Failed to read superblock\n");
        return -1;
    }

    struct ext2_superblock *sb = (struct ext2_superblock *)sb_buffer;

    if (sb->s_magic != EXT2_MAGIC) {
        kprintf("Ext2: Invalid magic number (%04x)\n", sb->s_magic);
        return -1;
    }

    fs->block_size       = 1024U << sb->s_log_block_size;
    fs->blocks_per_group = sb->s_blocks_per_group;
    fs->inodes_per_group = sb->s_inodes_per_group;
    fs->total_blocks     = sb->s_blocks_count;
    fs->total_inodes     = sb->s_inodes_count;
    fs->free_blocks      = sb->s_free_blocks_count;
    fs->free_inodes      = sb->s_free_inodes_count;
    fs->first_data_block = sb->s_first_data_block;
    fs->sectors_per_block = fs->block_size / 512;

    if (sb->s_rev_level >= 1) {
        fs->inode_size = sb->s_inode_size;
    } else {
        fs->inode_size = 128;
    }

    fs->block_group_count = (fs->total_blocks + fs->blocks_per_group - 1) /
                             fs->blocks_per_group;

    char name[17];
    memcpy(name, sb->s_volume_name, 16);
    name[16] = '\0';

    kprintf("Ext2: Mounted volume '%s'\n", name);
    kprintf("  Block size: %u, Inode size: %u\n",
            fs->block_size, fs->inode_size);
    kprintf("  Blocks: %u total, %u free\n",
            fs->total_blocks, fs->free_blocks);
    kprintf("  Inodes: %u total, %u free\n",
            fs->total_inodes, fs->free_inodes);
    kprintf("  Block groups: %u (%u blocks/group)\n",
            fs->block_group_count, fs->blocks_per_group);

    return 0;
}

int ext2_sync(struct ext2_instance *fs)
{

    (void)fs;
    return 0;
}
