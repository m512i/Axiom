#include <ext2.h>
#include <types.h>
#include <string.h>

struct ext2_instance;
struct ext2_inode;

extern int ext2_read_block(struct ext2_instance *fs, uint32_t block, void *buffer);
extern int ext2_write_block(struct ext2_instance *fs, uint32_t block, const void *buffer);
extern uint32_t ext2_alloc_block(struct ext2_instance *fs, uint32_t group);
extern int ext2_free_block(struct ext2_instance *fs, uint32_t block);

static uint32_t indirect_alloc_block(struct ext2_instance *fs, uint32_t hint_group)
{
    uint32_t block = ext2_alloc_block(fs, hint_group);
    if (block == 0) return 0;

    uint8_t zeros[4096];
    memset(zeros, 0, fs->block_size);
    if (ext2_write_block(fs, block, zeros) != 0) {
        ext2_free_block(fs, block);
        return 0;
    }

    return block;
}

int indirect_set_block(struct ext2_instance *fs, struct ext2_inode *inode,
                        uint32_t logical_block, uint32_t phys_block,
                        uint32_t hint_group)
{
    uint32_t ptrs = fs->block_size / 4;
    uint8_t buffer[4096];

    if (logical_block < 12) {
        inode->i_block[logical_block] = phys_block;
        return 0;
    }
    logical_block -= 12;

    if (logical_block < ptrs) {
        if (inode->i_block[12] == 0) {
            inode->i_block[12] = indirect_alloc_block(fs, hint_group);
            if (inode->i_block[12] == 0) return -1;
        }

        if (ext2_read_block(fs, inode->i_block[12], buffer) != 0) return -1;
        ((uint32_t *)buffer)[logical_block] = phys_block;
        return ext2_write_block(fs, inode->i_block[12], buffer);
    }
    logical_block -= ptrs;

    if (logical_block < ptrs * ptrs) {
        if (inode->i_block[13] == 0) {
            inode->i_block[13] = indirect_alloc_block(fs, hint_group);
            if (inode->i_block[13] == 0) return -1;
        }

        if (ext2_read_block(fs, inode->i_block[13], buffer) != 0) return -1;

        uint32_t idx1 = logical_block / ptrs;
        uint32_t idx2 = logical_block % ptrs;

        if (((uint32_t *)buffer)[idx1] == 0) {
            ((uint32_t *)buffer)[idx1] = indirect_alloc_block(fs, hint_group);
            if (((uint32_t *)buffer)[idx1] == 0) return -1;
            if (ext2_write_block(fs, inode->i_block[13], buffer) != 0) return -1;
        }

        uint32_t indirect = ((uint32_t *)buffer)[idx1];
        if (ext2_read_block(fs, indirect, buffer) != 0) return -1;
        ((uint32_t *)buffer)[idx2] = phys_block;
        return ext2_write_block(fs, indirect, buffer);
    }
    logical_block -= ptrs * ptrs;

    if (inode->i_block[14] == 0) {
        inode->i_block[14] = indirect_alloc_block(fs, hint_group);
        if (inode->i_block[14] == 0) return -1;
    }

    if (ext2_read_block(fs, inode->i_block[14], buffer) != 0) return -1;

    uint32_t idx1 = logical_block / (ptrs * ptrs);
    uint32_t rem  = logical_block % (ptrs * ptrs);
    uint32_t idx2 = rem / ptrs;
    uint32_t idx3 = rem % ptrs;

    if (((uint32_t *)buffer)[idx1] == 0) {
        ((uint32_t *)buffer)[idx1] = indirect_alloc_block(fs, hint_group);
        if (((uint32_t *)buffer)[idx1] == 0) return -1;
        if (ext2_write_block(fs, inode->i_block[14], buffer) != 0) return -1;
    }

    uint32_t dbl = ((uint32_t *)buffer)[idx1];
    if (ext2_read_block(fs, dbl, buffer) != 0) return -1;

    if (((uint32_t *)buffer)[idx2] == 0) {
        ((uint32_t *)buffer)[idx2] = indirect_alloc_block(fs, hint_group);
        if (((uint32_t *)buffer)[idx2] == 0) return -1;
        if (ext2_write_block(fs, dbl, buffer) != 0) return -1;
    }

    uint32_t sgl = ((uint32_t *)buffer)[idx2];
    if (ext2_read_block(fs, sgl, buffer) != 0) return -1;
    ((uint32_t *)buffer)[idx3] = phys_block;
    return ext2_write_block(fs, sgl, buffer);
}

static int indirect_free_single(struct ext2_instance *fs, uint32_t block)
{
    if (block == 0) return 0;

    uint8_t buffer[4096];
    if (ext2_read_block(fs, block, buffer) != 0) return -1;

    uint32_t ptrs = fs->block_size / 4;
    for (uint32_t i = 0; i < ptrs; i++) {
        uint32_t b = ((uint32_t *)buffer)[i];
        if (b != 0) ext2_free_block(fs, b);
    }

    return ext2_free_block(fs, block);
}

static int indirect_free_double(struct ext2_instance *fs, uint32_t block)
{
    if (block == 0) return 0;

    uint8_t buffer[4096];
    if (ext2_read_block(fs, block, buffer) != 0) return -1;

    uint32_t ptrs = fs->block_size / 4;
    for (uint32_t i = 0; i < ptrs; i++) {
        uint32_t b = ((uint32_t *)buffer)[i];
        if (b != 0) indirect_free_single(fs, b);
    }

    return ext2_free_block(fs, block);
}

int indirect_free_all(struct ext2_instance *fs, struct ext2_inode *inode)
{

    for (int i = 0; i < 12; i++) {
        if (inode->i_block[i] != 0) {
            ext2_free_block(fs, inode->i_block[i]);
            inode->i_block[i] = 0;
        }
    }

    if (inode->i_block[12] != 0) {
        indirect_free_single(fs, inode->i_block[12]);
        inode->i_block[12] = 0;
    }

    if (inode->i_block[13] != 0) {
        indirect_free_double(fs, inode->i_block[13]);
        inode->i_block[13] = 0;
    }

    if (inode->i_block[14] != 0) {
        uint8_t buffer[4096];
        if (ext2_read_block(fs, inode->i_block[14], buffer) == 0) {
            uint32_t ptrs = fs->block_size / 4;
            for (uint32_t i = 0; i < ptrs; i++) {
                uint32_t b = ((uint32_t *)buffer)[i];
                if (b != 0) indirect_free_double(fs, b);
            }
        }
        ext2_free_block(fs, inode->i_block[14]);
        inode->i_block[14] = 0;
    }

    return 0;
}
