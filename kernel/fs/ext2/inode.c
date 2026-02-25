#include <ext2.h>
#include <types.h>
#include <printf.h>
#include <string.h>

int ext2_get_bg_desc(struct ext2_instance *fs, uint32_t group,
                      struct ext2_bg_desc *desc)
{

    uint32_t bg_table_block = fs->first_data_block + 1;

    uint32_t descs_per_block = fs->block_size / sizeof(struct ext2_bg_desc);
    uint32_t block = bg_table_block + (group / descs_per_block);
    uint32_t offset = group % descs_per_block;

    uint8_t buffer[4096];
    if (ext2_read_block(fs, block, buffer) != 0) {
        return -1;
    }

    struct ext2_bg_desc *descs = (struct ext2_bg_desc *)buffer;
    memcpy(desc, &descs[offset], sizeof(struct ext2_bg_desc));

    return 0;
}

int ext2_read_inode(struct ext2_instance *fs, uint32_t ino,
                     struct ext2_inode *inode)
{
    if (ino == 0) return -1;

    uint32_t group = (ino - 1) / fs->inodes_per_group;
    uint32_t index = (ino - 1) % fs->inodes_per_group;

    struct ext2_bg_desc bg;
    if (ext2_get_bg_desc(fs, group, &bg) != 0) {
        return -1;
    }

    uint32_t inodes_per_block = fs->block_size / fs->inode_size;
    uint32_t block = bg.bg_inode_table + (index / inodes_per_block);
    uint32_t offset_in_block = (index % inodes_per_block) * fs->inode_size;

    uint8_t buffer[4096];
    if (ext2_read_block(fs, block, buffer) != 0) {
        return -1;
    }

    memcpy(inode, buffer + offset_in_block, sizeof(struct ext2_inode));

    return 0;
}

int ext2_write_inode(struct ext2_instance *fs, uint32_t ino,
                      const struct ext2_inode *inode)
{
    if (ino == 0) return -1;

    uint32_t group = (ino - 1) / fs->inodes_per_group;
    uint32_t index = (ino - 1) % fs->inodes_per_group;

    struct ext2_bg_desc bg;
    if (ext2_get_bg_desc(fs, group, &bg) != 0) {
        return -1;
    }

    uint32_t inodes_per_block = fs->block_size / fs->inode_size;
    uint32_t block = bg.bg_inode_table + (index / inodes_per_block);
    uint32_t offset_in_block = (index % inodes_per_block) * fs->inode_size;

    uint8_t buffer[4096];
    if (ext2_read_block(fs, block, buffer) != 0) {
        return -1;
    }

    memcpy(buffer + offset_in_block, inode, sizeof(struct ext2_inode));

    return ext2_write_block(fs, block, buffer);
}

uint32_t ext2_inode_get_block(struct ext2_instance *fs,
                               const struct ext2_inode *inode,
                               uint32_t logical_block)
{
    uint32_t ptrs_per_block = fs->block_size / 4;
    uint8_t buffer[4096];

    if (logical_block < 12) {
        return inode->i_block[logical_block];
    }
    logical_block -= 12;

    if (logical_block < ptrs_per_block) {
        if (inode->i_block[12] == 0) return 0;
        if (ext2_read_block(fs, inode->i_block[12], buffer) != 0) return 0;
        return ((uint32_t *)buffer)[logical_block];
    }
    logical_block -= ptrs_per_block;

    if (logical_block < ptrs_per_block * ptrs_per_block) {
        if (inode->i_block[13] == 0) return 0;
        if (ext2_read_block(fs, inode->i_block[13], buffer) != 0) return 0;

        uint32_t indirect = ((uint32_t *)buffer)[logical_block / ptrs_per_block];
        if (indirect == 0) return 0;
        if (ext2_read_block(fs, indirect, buffer) != 0) return 0;

        return ((uint32_t *)buffer)[logical_block % ptrs_per_block];
    }
    logical_block -= ptrs_per_block * ptrs_per_block;

    if (inode->i_block[14] == 0) return 0;
    if (ext2_read_block(fs, inode->i_block[14], buffer) != 0) return 0;

    uint32_t dbl = ((uint32_t *)buffer)[logical_block / (ptrs_per_block * ptrs_per_block)];
    if (dbl == 0) return 0;
    if (ext2_read_block(fs, dbl, buffer) != 0) return 0;

    uint32_t remaining = logical_block % (ptrs_per_block * ptrs_per_block);
    uint32_t sgl = ((uint32_t *)buffer)[remaining / ptrs_per_block];
    if (sgl == 0) return 0;
    if (ext2_read_block(fs, sgl, buffer) != 0) return 0;

    return ((uint32_t *)buffer)[remaining % ptrs_per_block];
}

int64_t ext2_inode_read_data(struct ext2_instance *fs,
                              const struct ext2_inode *inode,
                              uint64_t offset, void *buffer, uint64_t size)
{
    uint64_t file_size = inode->i_size;
    if (offset >= file_size) return 0;
    if (offset + size > file_size) size = file_size - offset;

    uint64_t bytes_read = 0;
    uint8_t block_buf[4096];

    while (size > 0) {
        uint32_t logical_block = (uint32_t)(offset / fs->block_size);
        uint32_t offset_in_block = (uint32_t)(offset % fs->block_size);
        uint32_t phys_block = ext2_inode_get_block(fs, inode, logical_block);

        uint64_t to_read = fs->block_size - offset_in_block;
        if (to_read > size) to_read = size;

        if (phys_block == 0) {

            memset((uint8_t *)buffer + bytes_read, 0, to_read);
        } else {
            if (ext2_read_block(fs, phys_block, block_buf) != 0) {
                return -1;
            }
            memcpy((uint8_t *)buffer + bytes_read,
                   block_buf + offset_in_block, to_read);
        }

        bytes_read += to_read;
        offset += to_read;
        size -= to_read;
    }

    return (int64_t)bytes_read;
}
