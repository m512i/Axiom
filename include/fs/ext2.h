#ifndef _AXIOM_EXT2_H
#define _AXIOM_EXT2_H

#include <types.h>

#define EXT2_MAGIC          0xEF53

#define EXT2_ROOT_INO       2
#define EXT2_FIRST_INO      11

#define EXT2_S_IFREG        0x8000
#define EXT2_S_IFDIR        0x4000
#define EXT2_S_IFLNK        0xA000
#define EXT2_S_IFBLK        0x6000
#define EXT2_S_IFCHR        0x2000

typedef int (*block_read_fn)(void *device, uint64_t lba, uint32_t count, void *buffer);
typedef int (*block_write_fn)(void *device, uint64_t lba, uint32_t count, const void *buffer);

struct ext2_superblock {
    uint32_t s_inodes_count;
    uint32_t s_blocks_count;
    uint32_t s_r_blocks_count;
    uint32_t s_free_blocks_count;
    uint32_t s_free_inodes_count;
    uint32_t s_first_data_block;
    uint32_t s_log_block_size;
    uint32_t s_log_frag_size;
    uint32_t s_blocks_per_group;
    uint32_t s_frags_per_group;
    uint32_t s_inodes_per_group;
    uint32_t s_mtime;
    uint32_t s_wtime;
    uint16_t s_mnt_count;
    uint16_t s_max_mnt_count;
    uint16_t s_magic;
    uint16_t s_state;
    uint16_t s_errors;
    uint16_t s_minor_rev_level;
    uint32_t s_lastcheck;
    uint32_t s_checkinterval;
    uint32_t s_creator_os;
    uint32_t s_rev_level;
    uint16_t s_def_resuid;
    uint16_t s_def_resgid;
    uint32_t s_first_ino;
    uint16_t s_inode_size;
    uint16_t s_block_group_nr;
    uint32_t s_feature_compat;
    uint32_t s_feature_incompat;
    uint32_t s_feature_ro_compat;
    uint8_t  s_uuid[16];
    char     s_volume_name[16];
    char     s_last_mounted[64];
    uint32_t s_algo_bitmap;
    uint8_t  s_prealloc_blocks;
    uint8_t  s_prealloc_dir_blocks;
    uint16_t s_padding1;
    uint8_t  s_journal_uuid[16];
    uint32_t s_journal_inum;
    uint32_t s_journal_dev;
    uint32_t s_last_orphan;
    uint8_t  s_reserved[788];
} __attribute__((packed));

struct ext2_instance {
    void     *device;
    uint32_t block_size;
    uint32_t blocks_per_group;
    uint32_t inodes_per_group;
    uint32_t inode_size;
    uint32_t total_blocks;
    uint32_t total_inodes;
    uint32_t free_blocks;
    uint32_t free_inodes;
    uint32_t block_group_count;
    uint32_t first_data_block;
    uint32_t sectors_per_block;
    block_read_fn  read;
    block_write_fn write;
};

struct ext2_inode {
    uint16_t i_mode;
    uint16_t i_uid;
    uint32_t i_size;
    uint32_t i_atime;
    uint32_t i_ctime;
    uint32_t i_mtime;
    uint32_t i_dtime;
    uint16_t i_gid;
    uint16_t i_links_count;
    uint32_t i_blocks;
    uint32_t i_flags;
    uint32_t i_osd1;
    uint32_t i_block[15];
    uint32_t i_generation;
    uint32_t i_file_acl;
    uint32_t i_dir_acl;
    uint32_t i_faddr;
    uint8_t  i_osd2[12];
} __attribute__((packed));

struct ext2_bg_desc {
    uint32_t bg_block_bitmap;
    uint32_t bg_inode_bitmap;
    uint32_t bg_inode_table;
    uint16_t bg_free_blocks_count;
    uint16_t bg_free_inodes_count;
    uint16_t bg_used_dirs_count;
    uint16_t bg_pad;
    uint8_t  bg_reserved[12];
} __attribute__((packed));

int  ext2_probe(void *device, block_read_fn read_fn);
int  ext2_mount(void *device, struct ext2_instance *fs, block_read_fn read_fn, block_write_fn write_fn);
int  ext2_sync(struct ext2_instance *fs);
int  ext2_read_block(struct ext2_instance *fs, uint32_t block, void *buffer);
int  ext2_write_block(struct ext2_instance *fs, uint32_t block, const void *buffer);

int      ext2_read_inode(struct ext2_instance *fs, uint32_t ino, struct ext2_inode *inode);
int      ext2_write_inode(struct ext2_instance *fs, uint32_t ino, const struct ext2_inode *inode);
uint32_t ext2_inode_get_block(struct ext2_instance *fs, const struct ext2_inode *inode, uint32_t logical_block);
int64_t  ext2_inode_read_data(struct ext2_instance *fs, const struct ext2_inode *inode, uint64_t offset, void *buffer, uint64_t size);

int  ext2_get_bg_desc(struct ext2_instance *fs, uint32_t group, struct ext2_bg_desc *desc);

uint32_t ext2_alloc_block(struct ext2_instance *fs, uint32_t group);
int      ext2_free_block(struct ext2_instance *fs, uint32_t block);
uint32_t ext2_alloc_inode(struct ext2_instance *fs, uint32_t group);
int      ext2_free_inode(struct ext2_instance *fs, uint32_t ino);

int  indirect_set_block(struct ext2_instance *fs, struct ext2_inode *inode, uint32_t logical_block, uint32_t phys_block, uint32_t hint_group);
int  indirect_free_all(struct ext2_instance *fs, struct ext2_inode *inode);

#endif 
