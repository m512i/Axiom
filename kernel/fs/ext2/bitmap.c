#include <ext2.h>
#include <types.h>
#include <string.h>

struct ext2_instance;
struct ext2_bg_desc;

extern int ext2_read_block(struct ext2_instance *fs, uint32_t block, void *buffer);
extern int ext2_write_block(struct ext2_instance *fs, uint32_t block, const void *buffer);
extern int bg_read_descriptor(struct ext2_instance *fs, uint32_t group, struct ext2_bg_desc *desc);
extern int bg_update_free_blocks(struct ext2_instance *fs, uint32_t group, int16_t delta);
extern int bg_update_free_inodes(struct ext2_instance *fs, uint32_t group, int16_t delta);

static inline int bitmap_test_bit(const uint8_t *bitmap, uint32_t bit)
{
    return (bitmap[bit / 8] >> (bit % 8)) & 1;
}

static inline void bitmap_set_bit(uint8_t *bitmap, uint32_t bit)
{
    bitmap[bit / 8] |= (1 << (bit % 8));
}

static inline void bitmap_clear_bit(uint8_t *bitmap, uint32_t bit)
{
    bitmap[bit / 8] &= ~(1 << (bit % 8));
}

uint32_t ext2_alloc_block(struct ext2_instance *fs, uint32_t group)
{
    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return 0;
    if (desc.bg_free_blocks_count == 0) return 0;

    uint8_t bitmap[4096];
    if (ext2_read_block(fs, desc.bg_block_bitmap, bitmap) != 0) return 0;

    for (uint32_t i = 0; i < fs->blocks_per_group; i++) {
        if (!bitmap_test_bit(bitmap, i)) {
            bitmap_set_bit(bitmap, i);

            if (ext2_write_block(fs, desc.bg_block_bitmap, bitmap) != 0) return 0;

            bg_update_free_blocks(fs, group, -1);

            return group * fs->blocks_per_group + i + fs->first_data_block;
        }
    }

    return 0;
}

int ext2_free_block(struct ext2_instance *fs, uint32_t block)
{
    if (block < fs->first_data_block) return -1;

    uint32_t relative = block - fs->first_data_block;
    uint32_t group = relative / fs->blocks_per_group;
    uint32_t index = relative % fs->blocks_per_group;

    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return -1;

    uint8_t bitmap[4096];
    if (ext2_read_block(fs, desc.bg_block_bitmap, bitmap) != 0) return -1;

    if (!bitmap_test_bit(bitmap, index)) {
        return -1;
    }

    bitmap_clear_bit(bitmap, index);

    if (ext2_write_block(fs, desc.bg_block_bitmap, bitmap) != 0) return -1;

    bg_update_free_blocks(fs, group, 1);

    return 0;
}

uint32_t ext2_alloc_inode(struct ext2_instance *fs, uint32_t group)
{
    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return 0;
    if (desc.bg_free_inodes_count == 0) return 0;

    uint8_t bitmap[4096];
    if (ext2_read_block(fs, desc.bg_inode_bitmap, bitmap) != 0) return 0;

    for (uint32_t i = 0; i < fs->inodes_per_group; i++) {
        if (!bitmap_test_bit(bitmap, i)) {
            bitmap_set_bit(bitmap, i);

            if (ext2_write_block(fs, desc.bg_inode_bitmap, bitmap) != 0) return 0;

            bg_update_free_inodes(fs, group, -1);

            return group * fs->inodes_per_group + i + 1;
        }
    }

    return 0;
}

int ext2_free_inode(struct ext2_instance *fs, uint32_t ino)
{
    if (ino == 0) return -1;

    uint32_t group = (ino - 1) / fs->inodes_per_group;
    uint32_t index = (ino - 1) % fs->inodes_per_group;

    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return -1;

    uint8_t bitmap[4096];
    if (ext2_read_block(fs, desc.bg_inode_bitmap, bitmap) != 0) return -1;

    if (!bitmap_test_bit(bitmap, index)) {
        return -1;
    }

    bitmap_clear_bit(bitmap, index);

    if (ext2_write_block(fs, desc.bg_inode_bitmap, bitmap) != 0) return -1;

    bg_update_free_inodes(fs, group, 1);

    return 0;
}

uint32_t ext2_count_free_blocks_in_group(struct ext2_instance *fs, uint32_t group)
{
    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return 0;

    uint8_t bitmap[4096];
    if (ext2_read_block(fs, desc.bg_block_bitmap, bitmap) != 0) return 0;

    uint32_t count = 0;
    for (uint32_t i = 0; i < fs->blocks_per_group; i++) {
        if (!bitmap_test_bit(bitmap, i)) count++;
    }

    return count;
}
