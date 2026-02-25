#ifndef _AXIOM_VFS_H
#define _AXIOM_VFS_H

#include <types.h>

#define VFS_FILE        0x01
#define VFS_DIRECTORY   0x02
#define VFS_SYMLINK     0x04
#define VFS_CHARDEV     0x08
#define VFS_BLOCKDEV    0x10

#define VFS_O_RDONLY    0x0000
#define VFS_O_WRONLY    0x0001
#define VFS_O_RDWR      0x0002
#define VFS_O_CREAT     0x0040
#define VFS_O_TRUNC     0x0200
#define VFS_O_APPEND    0x0400

#define VFS_SEEK_SET    0
#define VFS_SEEK_CUR    1
#define VFS_SEEK_END    2

struct vfs_stat {
    uint32_t type;
    uint64_t size;
    uint64_t blocks;
    uint32_t permissions;
    uint64_t inode;
    uint64_t created;
    uint64_t modified;
    uint64_t accessed;
};

struct vfs_dirent {
    char     name[256];
    uint32_t type;
    uint64_t inode;
    uint64_t size;
};

struct fs_operations {
    int     (*open)(void *fs_data, const char *path, int flags, void **file_data);
    int     (*close)(void *file_data);
    int64_t (*read)(void *file_data, void *buffer, uint64_t size);
    int64_t (*write)(void *file_data, const void *buffer, uint64_t size);
    int64_t (*seek)(void *file_data, int64_t offset, int whence);
    int     (*stat)(void *fs_data, const char *path, struct vfs_stat *st);
    int     (*mkdir)(void *fs_data, const char *path);
    int     (*unlink)(void *fs_data, const char *path);
    int     (*readdir)(void *file_data, struct vfs_dirent *entry);
    int     (*ioctl)(void *file_data, uint64_t request, void *arg);
    int     (*sync)(void *fs_data);
};

void    vfs_init(void);
int     vfs_mount(const char *path, struct fs_operations *ops, void *fs_data);
int     vfs_unmount(const char *path);
int     vfs_open(const char *path, int flags);
int     vfs_close(int fd);
int64_t vfs_read(int fd, void *buffer, uint64_t size);
int64_t vfs_write(int fd, const void *buffer, uint64_t size);
int64_t vfs_seek(int fd, int64_t offset, int whence);
int     vfs_readdir(int fd, struct vfs_dirent *entry);
int     vfs_mkdir(const char *path);
int     vfs_unlink(const char *path);
int     vfs_stat(const char *path, struct vfs_stat *st);
int     vfs_ioctl(int fd, uint64_t request, void *arg);
int     vfs_fsync(int fd);
int     vfs_rename(const char *oldpath, const char *newpath);
void    vfs_sync(void);

void inode_cache_init(void);
void dentry_cache_init(void);

void mount_init(void);
int  fs_register(const char *name, int (*probe)(void *), int (*mount)(void *, void **), int (*unmount)(void *));
int  fs_register_full(const char *name, int (*probe)(void *), int (*mount)(void *, void **),
                       int (*unmount)(void *), struct fs_operations *ops);
int  mount_device(const char *path, void *device);

void buffer_cache_init(void);
void page_cache_init(void);

void writeback_init(void);
void writeback_check(void);
void writeback_flush(void);
void writeback_sync(void);

#endif
