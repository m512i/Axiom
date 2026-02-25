#include <vfs.h>
#include <types.h>
#include <string.h>

#define MAX_CACHED_INODES   512

struct vfs_inode {
    uint64_t ino;
    uint32_t type;
    uint32_t permissions;
    uint32_t uid;
    uint32_t gid;
    uint64_t size;
    uint64_t blocks;
    uint64_t atime;
    uint64_t mtime;
    uint64_t ctime;
    uint32_t nlinks;
    uint32_t ref_count;
    int      dirty;
    void     *fs_data;
    void     *fs_instance;
};

static struct vfs_inode inode_cache[MAX_CACHED_INODES];
static int cache_initialized = 0;

void inode_cache_init(void)
{
    memset(inode_cache, 0, sizeof(inode_cache));
    cache_initialized = 1;
}

struct vfs_inode *inode_alloc(void)
{
    for (int i = 0; i < MAX_CACHED_INODES; i++) {
        if (inode_cache[i].ref_count == 0 && inode_cache[i].ino == 0) {
            memset(&inode_cache[i], 0, sizeof(struct vfs_inode));
            inode_cache[i].ref_count = 1;
            return &inode_cache[i];
        }
    }

    for (int i = 0; i < MAX_CACHED_INODES; i++) {
        if (inode_cache[i].ref_count == 0 && !inode_cache[i].dirty) {
            memset(&inode_cache[i], 0, sizeof(struct vfs_inode));
            inode_cache[i].ref_count = 1;
            return &inode_cache[i];
        }
    }

    return (struct vfs_inode *)0;
}

struct vfs_inode *inode_get(void *fs_instance, uint64_t ino)
{
    for (int i = 0; i < MAX_CACHED_INODES; i++) {
        if (inode_cache[i].ino == ino &&
            inode_cache[i].fs_instance == fs_instance &&
            inode_cache[i].ref_count > 0) {
            inode_cache[i].ref_count++;
            return &inode_cache[i];
        }
    }
    return (struct vfs_inode *)0;
}

void inode_put(struct vfs_inode *inode)
{
    if (!inode) return;

    if (inode->ref_count > 0) {
        inode->ref_count--;
    }

    if (inode->ref_count == 0 && inode->nlinks == 0) {
        inode->ino = 0;
        inode->fs_data = (void *)0;
        inode->fs_instance = (void *)0;
    }
}

void inode_mark_dirty(struct vfs_inode *inode)
{
    if (inode) {
        inode->dirty = 1;
    }
}

void inode_sync_all(void)
{
    for (int i = 0; i < MAX_CACHED_INODES; i++) {
        if (inode_cache[i].dirty && inode_cache[i].ref_count > 0) {

            inode_cache[i].dirty = 0;
        }
    }
}
