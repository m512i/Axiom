#include <vfs.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define DEVFS_MAX_DEVICES   64

#define DEV_CHAR    1
#define DEV_BLOCK   2

struct devfs_device {
    char     name[32];
    int      type;
    int      active;

    int64_t (*read)(void *dev_data, void *buf, uint64_t size);
    int64_t (*write)(void *dev_data, const void *buf, uint64_t size);
    int     (*ioctl)(void *dev_data, uint64_t request, void *arg);
    void    *dev_data;
};

struct devfs_file {
    struct devfs_device *dev;
    int     in_use;
    int     dir_index;
};

#define DEVFS_MAX_OPEN  64

static struct devfs_device devices[DEVFS_MAX_DEVICES];
static struct devfs_file   open_files[DEVFS_MAX_OPEN];
static int devfs_initialized = 0;

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t devfs_lock = 0;

int devfs_register(const char *name, int type,
                   int64_t (*read_fn)(void *, void *, uint64_t),
                   int64_t (*write_fn)(void *, const void *, uint64_t),
                   int (*ioctl_fn)(void *, uint64_t, void *),
                   void *dev_data)
{
    spinlock_acquire(&devfs_lock);

    for (int i = 0; i < DEVFS_MAX_DEVICES; i++) {
        if (!devices[i].active) {
            int j = 0;
            while (name[j] && j < 31) {
                devices[i].name[j] = name[j];
                j++;
            }
            devices[i].name[j] = '\0';
            devices[i].type     = type;
            devices[i].read     = read_fn;
            devices[i].write    = write_fn;
            devices[i].ioctl    = ioctl_fn;
            devices[i].dev_data = dev_data;
            devices[i].active   = 1;

            spinlock_release(&devfs_lock);
            return 0;
        }
    }

    spinlock_release(&devfs_lock);
    return -1;
}

int devfs_unregister(const char *name)
{
    spinlock_acquire(&devfs_lock);

    for (int i = 0; i < DEVFS_MAX_DEVICES; i++) {
        if (devices[i].active && strcmp(devices[i].name, name) == 0) {
            devices[i].active = 0;
            spinlock_release(&devfs_lock);
            return 0;
        }
    }

    spinlock_release(&devfs_lock);
    return -1;
}

static struct devfs_device *devfs_find(const char *name)
{
    for (int i = 0; i < DEVFS_MAX_DEVICES; i++) {
        if (devices[i].active && strcmp(devices[i].name, name) == 0) {
            return &devices[i];
        }
    }
    return (struct devfs_device *)0;
}

static int devfs_open(void *fs_data, const char *path, int flags, void **file_data)
{
    (void)fs_data;
    (void)flags;

    if (*path == '/') path++;

    if (*path == '\0') {
        for (int i = 0; i < DEVFS_MAX_OPEN; i++) {
            if (!open_files[i].in_use) {
                open_files[i].dev = (struct devfs_device *)0;
                open_files[i].in_use = 1;
                open_files[i].dir_index = 0;
                *file_data = &open_files[i];
                return 0;
            }
        }
        return -1;
    }

    struct devfs_device *dev = devfs_find(path);
    if (!dev) return -1;

    for (int i = 0; i < DEVFS_MAX_OPEN; i++) {
        if (!open_files[i].in_use) {
            open_files[i].dev = dev;
            open_files[i].in_use = 1;
            open_files[i].dir_index = 0;
            *file_data = &open_files[i];
            return 0;
        }
    }
    return -1;
}

static int devfs_close(void *file_data)
{
    struct devfs_file *f = (struct devfs_file *)file_data;
    if (f) f->in_use = 0;
    return 0;
}

static int64_t devfs_read(void *file_data, void *buf, uint64_t size)
{
    struct devfs_file *f = (struct devfs_file *)file_data;
    if (!f || !f->dev || !f->dev->read) return -1;
    return f->dev->read(f->dev->dev_data, buf, size);
}

static int64_t devfs_write(void *file_data, const void *buf, uint64_t size)
{
    struct devfs_file *f = (struct devfs_file *)file_data;
    if (!f || !f->dev || !f->dev->write) return -1;
    return f->dev->write(f->dev->dev_data, buf, size);
}

static int64_t devfs_seek(void *file_data, int64_t offset, int whence)
{
    (void)file_data;
    (void)offset;
    (void)whence;
    return -1;
}

static int devfs_stat(void *fs_data, const char *path, struct vfs_stat *st)
{
    (void)fs_data;

    if (*path == '/') path++;

    memset(st, 0, sizeof(*st));

    if (*path == '\0') {
        st->type = VFS_DIRECTORY;
        return 0;
    }

    struct devfs_device *dev = devfs_find(path);
    if (!dev) return -1;

    st->type = (dev->type == DEV_CHAR) ? VFS_CHARDEV : VFS_BLOCKDEV;
    st->size = 0;
    return 0;
}

static int devfs_readdir(void *file_data, struct vfs_dirent *entry)
{
    struct devfs_file *f = (struct devfs_file *)file_data;
    if (!f) return -1;

    while (f->dir_index < DEVFS_MAX_DEVICES) {
        int idx = f->dir_index++;
        if (devices[idx].active) {
            int j = 0;
            while (devices[idx].name[j] && j < 255) {
                entry->name[j] = devices[idx].name[j];
                j++;
            }
            entry->name[j] = '\0';
            entry->type = (devices[idx].type == DEV_CHAR) ? VFS_CHARDEV : VFS_BLOCKDEV;
            entry->size = 0;
            entry->inode = (uint64_t)idx;
            return 0;
        }
    }

    return -1;
}

static int devfs_ioctl(void *file_data, uint64_t request, void *arg)
{
    struct devfs_file *f = (struct devfs_file *)file_data;
    if (!f || !f->dev || !f->dev->ioctl) return -1;
    return f->dev->ioctl(f->dev->dev_data, request, arg);
}

static struct fs_operations devfs_ops = {
    .open    = devfs_open,
    .close   = devfs_close,
    .read    = devfs_read,
    .write   = devfs_write,
    .seek    = devfs_seek,
    .stat    = devfs_stat,
    .mkdir   = (void *)0,
    .unlink  = (void *)0,
    .readdir = devfs_readdir,
    .ioctl   = devfs_ioctl,
    .sync    = (void *)0,
};

static int64_t null_read(void *data, void *buf, uint64_t size)
{
    (void)data; (void)buf; (void)size;
    return 0;
}

static int64_t null_write(void *data, const void *buf, uint64_t size)
{
    (void)data; (void)buf;
    return (int64_t)size;
}

static int64_t zero_read(void *data, void *buf, uint64_t size)
{
    (void)data;
    memset(buf, 0, size);
    return (int64_t)size;
}

extern char kbd_getchar(void);
extern int  kbd_has_data(void);

static int64_t kbd_dev_read(void *data, void *buf, uint64_t size)
{
    (void)data;
    uint64_t i = 0;
    char *cbuf = (char *)buf;

    while (i == 0) {
        while (i < size) {
            char c = kbd_getchar();
            if (c == 0) break;
            cbuf[i++] = c;
        }
        if (i == 0) {

            __asm__ volatile ("sti; hlt");
        }
    }
    return (int64_t)i;
}

void devfs_init(void)
{
    memset(devices, 0, sizeof(devices));
    memset(open_files, 0, sizeof(open_files));

    vfs_mount("/dev", &devfs_ops, (void *)0);

    devfs_register("null", DEV_CHAR, null_read, null_write, (void *)0, (void *)0);
    devfs_register("zero", DEV_CHAR, zero_read, null_write, (void *)0, (void *)0);
    devfs_register("kbd",  DEV_CHAR, kbd_dev_read, (void *)0, (void *)0, (void *)0);

    devfs_initialized = 1;
    kprintf("DevFS: Mounted at /dev (null, zero, kbd)\n");
}
