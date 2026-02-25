#include <vfs.h>
#include <types.h>
#include <printf.h>
#include <string.h>

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t vfs_lock = 0;

#define MAX_MOUNT_POINTS    16
#define MAX_OPEN_FILES      256
#define MAX_PATH_LENGTH     256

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

struct mount_point {
    char                path[MAX_PATH_LENGTH];
    struct fs_operations *ops;
    void                *fs_data;
    int                 active;
};

struct file_descriptor {
    struct mount_point  *mount;
    void                *file_data;
    int                 flags;
    uint64_t            offset;
    int                 in_use;
};

static struct mount_point mounts[MAX_MOUNT_POINTS];
static struct file_descriptor fd_table[MAX_OPEN_FILES];

void vfs_init(void)
{
    memset(mounts, 0, sizeof(mounts));
    memset(fd_table, 0, sizeof(fd_table));

    kprintf("VFS: Initialized\n");
}

static struct mount_point *vfs_find_mount(const char *path)
{
    struct mount_point *best = (struct mount_point *)0;
    int best_len = 0;

    for (int i = 0; i < MAX_MOUNT_POINTS; i++) {
        if (!mounts[i].active) continue;

        int len = 0;
        const char *mp = mounts[i].path;
        const char *p = path;

        while (*mp && *mp == *p) {
            mp++;
            p++;
            len++;
        }

        if (*mp == '\0' && len > best_len) {
            best = &mounts[i];
            best_len = len;
        }
    }

    return best;
}

static int vfs_alloc_fd(void)
{
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (!fd_table[i].in_use) {
            fd_table[i].in_use = 1;
            return i;
        }
    }
    return -1;
}

int vfs_mount(const char *path, struct fs_operations *ops, void *fs_data)
{
    for (int i = 0; i < MAX_MOUNT_POINTS; i++) {
        if (!mounts[i].active) {
            int j = 0;
            while (path[j] && j < MAX_PATH_LENGTH - 1) {
                mounts[i].path[j] = path[j];
                j++;
            }
            mounts[i].path[j] = '\0';
            mounts[i].ops = ops;
            mounts[i].fs_data = fs_data;
            mounts[i].active = 1;

            kprintf("VFS: Mounted filesystem at %s\n", path);
            return 0;
        }
    }

    kprintf("VFS: No free mount points\n");
    return -1;
}

int vfs_unmount(const char *path)
{
    for (int i = 0; i < MAX_MOUNT_POINTS; i++) {
        if (mounts[i].active && strcmp(mounts[i].path, path) == 0) {
            if (mounts[i].ops->sync) {
                mounts[i].ops->sync(mounts[i].fs_data);
            }
            mounts[i].active = 0;
            kprintf("VFS: Unmounted %s\n", path);
            return 0;
        }
    }
    return -1;
}

int vfs_open(const char *path, int flags)
{
    spinlock_acquire(&vfs_lock);

    struct mount_point *mp = vfs_find_mount(path);
    if (!mp || !mp->ops->open) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    int fd = vfs_alloc_fd();
    if (fd < 0) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    const char *rel_path = path + strlen(mp->path);
    if (*rel_path == '\0') rel_path = "/";

    void *file_data = (void *)0;
    int ret = mp->ops->open(mp->fs_data, rel_path, flags, &file_data);
    if (ret != 0) {
        fd_table[fd].in_use = 0;
        spinlock_release(&vfs_lock);
        return -1;
    }

    fd_table[fd].mount = mp;
    fd_table[fd].file_data = file_data;
    fd_table[fd].flags = flags;
    fd_table[fd].offset = 0;

    spinlock_release(&vfs_lock);
    return fd;
}

int vfs_close(int fd)
{
    spinlock_acquire(&vfs_lock);

    if (fd < 0 || fd >= MAX_OPEN_FILES || !fd_table[fd].in_use) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    struct file_descriptor *f = &fd_table[fd];
    int ret = 0;

    if (f->mount && f->mount->ops->close) {
        ret = f->mount->ops->close(f->file_data);
    }

    f->in_use = 0;
    f->file_data = (void *)0;
    f->mount = (struct mount_point *)0;

    spinlock_release(&vfs_lock);
    return ret;
}

int64_t vfs_read(int fd, void *buffer, uint64_t size)
{
    spinlock_acquire(&vfs_lock);
    if (fd < 0 || fd >= MAX_OPEN_FILES || !fd_table[fd].in_use) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    struct file_descriptor *f = &fd_table[fd];
    if (!f->mount || !f->mount->ops->read) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    int64_t bytes = f->mount->ops->read(f->file_data, buffer, size);
    if (bytes > 0) {
        f->offset += bytes;
    }
    spinlock_release(&vfs_lock);
    return bytes;
}

int64_t vfs_write(int fd, const void *buffer, uint64_t size)
{
    spinlock_acquire(&vfs_lock);
    if (fd < 0 || fd >= MAX_OPEN_FILES || !fd_table[fd].in_use) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    struct file_descriptor *f = &fd_table[fd];
    if (!f->mount || !f->mount->ops->write) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    int64_t bytes = f->mount->ops->write(f->file_data, buffer, size);
    if (bytes > 0) {
        f->offset += bytes;
    }
    spinlock_release(&vfs_lock);
    return bytes;
}

int64_t vfs_seek(int fd, int64_t offset, int whence)
{
    spinlock_acquire(&vfs_lock);
    if (fd < 0 || fd >= MAX_OPEN_FILES || !fd_table[fd].in_use) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    struct file_descriptor *f = &fd_table[fd];
    if (!f->mount || !f->mount->ops->seek) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    int64_t ret = f->mount->ops->seek(f->file_data, offset, whence);
    spinlock_release(&vfs_lock);
    return ret;
}

int vfs_readdir(int fd, struct vfs_dirent *entry)
{
    spinlock_acquire(&vfs_lock);
    if (fd < 0 || fd >= MAX_OPEN_FILES || !fd_table[fd].in_use) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    struct file_descriptor *f = &fd_table[fd];
    if (!f->mount || !f->mount->ops->readdir) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    int ret = f->mount->ops->readdir(f->file_data, entry);
    spinlock_release(&vfs_lock);
    return ret;
}

int vfs_mkdir(const char *path)
{
    struct mount_point *mp = vfs_find_mount(path);
    if (!mp || !mp->ops->mkdir) return -1;

    const char *rel_path = path + strlen(mp->path);
    if (*rel_path == '\0') rel_path = "/";

    return mp->ops->mkdir(mp->fs_data, rel_path);
}

int vfs_unlink(const char *path)
{
    struct mount_point *mp = vfs_find_mount(path);
    if (!mp || !mp->ops->unlink) return -1;

    const char *rel_path = path + strlen(mp->path);
    if (*rel_path == '\0') rel_path = "/";

    return mp->ops->unlink(mp->fs_data, rel_path);
}

int vfs_fsync(int fd)
{
    spinlock_acquire(&vfs_lock);
    if (fd < 0 || fd >= MAX_OPEN_FILES || !fd_table[fd].in_use) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    struct file_descriptor *f = &fd_table[fd];
    if (f->mount && f->mount->ops->sync) {
        f->mount->ops->sync(f->mount->fs_data);
    }
    spinlock_release(&vfs_lock);
    return 0;
}

int vfs_rename(const char *oldpath, const char *newpath)
{
    struct mount_point *mp_old = vfs_find_mount(oldpath);
    struct mount_point *mp_new = vfs_find_mount(newpath);
    if (!mp_old || !mp_new || mp_old != mp_new) return -1;
    if (!mp_old->ops->unlink) return -1;

    const char *rel_old = oldpath + strlen(mp_old->path);
    if (*rel_old == '\0') rel_old = "/";
    const char *rel_new = newpath + strlen(mp_new->path);
    if (*rel_new == '\0') rel_new = "/";

    extern int fat32_vfs_rename_impl(void *fs_data, const char *oldp, const char *newp);
    return fat32_vfs_rename_impl(mp_old->fs_data, rel_old, rel_new);
}

int vfs_stat(const char *path, struct vfs_stat *st)
{
    struct mount_point *mp = vfs_find_mount(path);
    if (!mp || !mp->ops->stat) return -1;

    const char *rel_path = path + strlen(mp->path);
    if (*rel_path == '\0') rel_path = "/";

    return mp->ops->stat(mp->fs_data, rel_path, st);
}

int vfs_ioctl(int fd, uint64_t request, void *arg)
{
    spinlock_acquire(&vfs_lock);
    if (fd < 0 || fd >= MAX_OPEN_FILES || !fd_table[fd].in_use) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    struct file_descriptor *f = &fd_table[fd];
    if (!f->mount || !f->mount->ops->ioctl) {
        spinlock_release(&vfs_lock);
        return -1;
    }

    int ret = f->mount->ops->ioctl(f->file_data, request, arg);
    spinlock_release(&vfs_lock);
    return ret;
}

void vfs_sync(void)
{
    for (int i = 0; i < MAX_MOUNT_POINTS; i++) {
        if (mounts[i].active && mounts[i].ops->sync) {
            mounts[i].ops->sync(mounts[i].fs_data);
        }
    }
}
