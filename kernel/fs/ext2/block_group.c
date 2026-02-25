#include <ext2.h>
#include <types.h>
#include <printf.h>
#include <string.h>

int bg_read_descriptor(struct ext2_instance *fs, uint32_t group,
                        struct ext2_bg_desc *desc)
{
    uint32_t bg_table_block = fs->first_data_block + 1;
    uint32_t descs_per_block = fs->block_size / sizeof(struct ext2_bg_desc);
    uint32_t block = bg_table_block + (group / descs_per_block);
    uint32_t offset = group % descs_per_block;

    uint8_t buffer[4096];
    if (ext2_read_block(fs, block, buffer) != 0) return -1;

    memcpy(desc, &((struct ext2_bg_desc *)buffer)[offset],
           sizeof(struct ext2_bg_desc));
    return 0;
}

int bg_write_descriptor(struct ext2_instance *fs, uint32_t group,
                         const struct ext2_bg_desc *desc)
{
    uint32_t bg_table_block = fs->first_data_block + 1;
    uint32_t descs_per_block = fs->block_size / sizeof(struct ext2_bg_desc);
    uint32_t block = bg_table_block + (group / descs_per_block);
    uint32_t offset = group % descs_per_block;

    uint8_t buffer[4096];
    if (ext2_read_block(fs, block, buffer) != 0) return -1;

    memcpy(&((struct ext2_bg_desc *)buffer)[offset], desc,
           sizeof(struct ext2_bg_desc));

    return ext2_write_block(fs, block, buffer);
}

int bg_find_free_block_group(struct ext2_instance *fs, uint32_t hint_group)
{
    struct ext2_bg_desc desc;

    if (hint_group < fs->block_group_count) {
        if (bg_read_descriptor(fs, hint_group, &desc) == 0) {
            if (desc.bg_free_blocks_count > 0) {
                return (int)hint_group;
            }
        }
    }

    for (uint32_t i = 0; i < fs->block_group_count; i++) {
        if (bg_read_descriptor(fs, i, &desc) == 0) {
            if (desc.bg_free_blocks_count > 0) {
                return (int)i;
            }
        }
    }

    return -1;
}

int bg_find_free_inode_group(struct ext2_instance *fs, int is_directory)
{
    struct ext2_bg_desc desc;
    int best_group = -1;
    uint16_t best_free = 0;

    for (uint32_t i = 0; i < fs->block_group_count; i++) {
        if (bg_read_descriptor(fs, i, &desc) != 0) continue;
        if (desc.bg_free_inodes_count == 0) continue;

        if (is_directory) {

            if (best_group < 0 || desc.bg_free_inodes_count > best_free) {
                best_group = (int)i;
                best_free = desc.bg_free_inodes_count;
            }
        } else {

            return (int)i;
        }
    }

    return best_group;
}

int bg_update_free_blocks(struct ext2_instance *fs, uint32_t group, int16_t delta)
{
    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return -1;

    int32_t new_count = (int32_t)desc.bg_free_blocks_count + delta;
    if (new_count < 0) new_count = 0;
    desc.bg_free_blocks_count = (uint16_t)new_count;

    return bg_write_descriptor(fs, group, &desc);
}

int bg_update_free_inodes(struct ext2_instance *fs, uint32_t group, int16_t delta)
{
    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return -1;

    int32_t new_count = (int32_t)desc.bg_free_inodes_count + delta;
    if (new_count < 0) new_count = 0;
    desc.bg_free_inodes_count = (uint16_t)new_count;

    return bg_write_descriptor(fs, group, &desc);
}

int bg_update_used_dirs(struct ext2_instance *fs, uint32_t group, int16_t delta)
{
    struct ext2_bg_desc desc;
    if (bg_read_descriptor(fs, group, &desc) != 0) return -1;

    int32_t new_count = (int32_t)desc.bg_used_dirs_count + delta;
    if (new_count < 0) new_count = 0;
    desc.bg_used_dirs_count = (uint16_t)new_count;

    return bg_write_descriptor(fs, group, &desc);
}
