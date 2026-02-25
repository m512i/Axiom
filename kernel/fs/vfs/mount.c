#include <vfs.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define MAX_FS_TYPES    8

struct fs_type {
    char name[32];
    int  (*probe)(void *device);
    int  (*mount)(void *device, void **fs_data);
    int  (*unmount)(void *fs_data);
    struct fs_operations *ops;
    int  registered;
};

static struct fs_type fs_types[MAX_FS_TYPES];

void mount_init(void)
{
    memset(fs_types, 0, sizeof(fs_types));
    kprintf("Mount: Subsystem initialized\n");
}

int fs_register(const char *name,
                int (*probe)(void *device),
                int (*mount_fn)(void *device, void **fs_data),
                int (*unmount_fn)(void *fs_data))
{
    for (int i = 0; i < MAX_FS_TYPES; i++) {
        if (!fs_types[i].registered) {
            int j = 0;
            while (name[j] && j < 31) {
                fs_types[i].name[j] = name[j];
                j++;
            }
            fs_types[i].name[j] = '\0';
            fs_types[i].probe = probe;
            fs_types[i].mount = mount_fn;
            fs_types[i].unmount = unmount_fn;
            fs_types[i].ops = (struct fs_operations *)0;
            fs_types[i].registered = 1;

            kprintf("Mount: Registered filesystem '%s'\n", name);
            return 0;
        }
    }
    return -1;
}

int fs_register_full(const char *name,
                     int (*probe)(void *device),
                     int (*mount_fn)(void *device, void **fs_data),
                     int (*unmount_fn)(void *fs_data),
                     struct fs_operations *ops)
{
    int ret = fs_register(name, probe, mount_fn, unmount_fn);
    if (ret == 0 && ops) {

        for (int i = 0; i < MAX_FS_TYPES; i++) {
            if (fs_types[i].registered && strcmp(fs_types[i].name, name) == 0) {
                fs_types[i].ops = ops;
                break;
            }
        }
    }
    return ret;
}

int fs_unregister(const char *name)
{
    for (int i = 0; i < MAX_FS_TYPES; i++) {
        if (fs_types[i].registered && strcmp(fs_types[i].name, name) == 0) {
            fs_types[i].registered = 0;
            return 0;
        }
    }
    return -1;
}

struct fs_type *fs_detect(void *device)
{
    for (int i = 0; i < MAX_FS_TYPES; i++) {
        if (fs_types[i].registered && fs_types[i].probe) {
            if (fs_types[i].probe(device) == 0) {
                return &fs_types[i];
            }
        }
    }
    return (struct fs_type *)0;
}

int mount_device(const char *path, void *device)
{
    struct fs_type *type = fs_detect(device);
    if (!type) {
        kprintf("Mount: No filesystem detected on device\n");
        return -1;
    }

    void *fs_data = (void *)0;
    if (type->mount(device, &fs_data) != 0) {
        kprintf("Mount: Failed to mount '%s' filesystem\n", type->name);
        return -1;
    }

    kprintf("Mount: Detected '%s' filesystem, mounting at %s\n",
            type->name, path);

    if (type->ops) {
        return vfs_mount(path, type->ops, fs_data);
    }

    kprintf("Mount: Warning - no VFS ops for '%s'\n", type->name);
    return 0;
}
