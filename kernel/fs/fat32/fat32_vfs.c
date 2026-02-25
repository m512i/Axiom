#include <fat32.h>
#include <vfs.h>
#include <block.h>
#include <types.h>
#include <printf.h>
#include <string.h>
#include <mm.h>

#define FAT32_MAX_OPEN_FILES    64

struct fat32_vfs_file {
    struct fat32_instance *fs;
    uint32_t start_cluster;
    uint32_t orig_cluster;
    uint32_t dir_cluster;
    uint64_t offset;
    uint64_t size;
    int      flags;
    int      dirty;
    int      is_dir;
    int      in_use;
    uint32_t dir_read_cluster;
    uint32_t dir_read_index;
    char     name[12];
};

struct fat32_vfs_mount {
    struct fat32_instance fs;
    struct fat32_vfs_file files[FAT32_MAX_OPEN_FILES];
};

static int fat32_vfs_open(void *fs_data, const char *path, int flags, void **file_data);
static int fat32_vfs_close(void *file_data);
static int64_t fat32_vfs_read(void *file_data, void *buffer, uint64_t size);
static int64_t fat32_vfs_write(void *file_data, const void *buffer, uint64_t size);
static int64_t fat32_vfs_seek(void *file_data, int64_t offset, int whence);
static int fat32_vfs_stat(void *fs_data, const char *path, struct vfs_stat *st);
static int fat32_vfs_mkdir(void *fs_data, const char *path);
static int fat32_vfs_unlink(void *fs_data, const char *path);
static int fat32_vfs_readdir(void *file_data, struct vfs_dirent *entry);
static int fat32_vfs_sync(void *fs_data);

static struct fs_operations fat32_ops = {
    .open    = fat32_vfs_open,
    .close   = fat32_vfs_close,
    .read    = fat32_vfs_read,
    .write   = fat32_vfs_write,
    .seek    = fat32_vfs_seek,
    .stat    = fat32_vfs_stat,
    .mkdir   = fat32_vfs_mkdir,
    .unlink  = fat32_vfs_unlink,
    .readdir = fat32_vfs_readdir,
    .sync    = fat32_vfs_sync,
};

static int fat32_resolve_path(struct fat32_instance *fs, const char *path,
                               struct fat32_dir_entry *result,
                               uint32_t *parent_cluster)
{
    uint32_t cluster = fs->root_cluster;

    if (*path == '/') path++;
    if (*path == '\0') {

        memset(result, 0, sizeof(*result));
        result->attributes = 0x10;
        dir_set_start_cluster(result, fs->root_cluster);
        if (parent_cluster) *parent_cluster = fs->root_cluster;
        return 0;
    }

    char component[13];
    while (*path) {

        int i = 0;
        while (*path && *path != '/' && i < 12) {
            component[i++] = *path++;
        }
        component[i] = '\0';
        if (*path == '/') path++;

        uint32_t prev_cluster = cluster;
        struct fat32_dir_entry entry;
        if (dir_find_entry(fs, cluster, component, &entry) != 0) {

            if (parent_cluster) *parent_cluster = cluster;
            return -1;
        }

        if (*path != '\0') {

            if (!(entry.attributes & 0x10)) return -1;
            cluster = dir_get_start_cluster(&entry);
        } else {

            memcpy(result, &entry, sizeof(entry));
            if (parent_cluster) *parent_cluster = prev_cluster;
            return 0;
        }
    }

    return -1;
}

static void fat32_make_83_name(const char *name, char out_name[8], char out_ext[3])
{
    memset(out_name, ' ', 8);
    memset(out_ext, ' ', 3);

    const char *dot = (const char *)0;
    for (const char *p = name; *p; p++) {
        if (*p == '.') dot = p;
    }

    int i = 0;
    const char *p = name;
    if (dot) {
        while (p < dot && i < 8) {
            char c = *p++;
            if (c >= 'a' && c <= 'z') c -= 32;
            out_name[i++] = c;
        }
        p = dot + 1;
        i = 0;
        while (*p && i < 3) {
            char c = *p++;
            if (c >= 'a' && c <= 'z') c -= 32;
            out_ext[i++] = c;
        }
    } else {
        while (*p && i < 8) {
            char c = *p++;
            if (c >= 'a' && c <= 'z') c -= 32;
            out_name[i++] = c;
        }
    }
}

static int fat32_vfs_open(void *fs_data, const char *path, int flags, void **file_data)
{
    struct fat32_vfs_mount *m = (struct fat32_vfs_mount *)fs_data;
    struct fat32_instance *fs = &m->fs;

    struct fat32_dir_entry entry;
    uint32_t parent_cluster = fs->root_cluster;

    int found = fat32_resolve_path(fs, path, &entry, &parent_cluster);

    if (found != 0) {

        if (!(flags & VFS_O_CREAT)) return -1;

        struct fat32_dir_entry new_entry;
        memset(&new_entry, 0, sizeof(new_entry));

        const char *fname = path;
        for (const char *p = path; *p; p++) {
            if (*p == '/') fname = p + 1;
        }

        fat32_make_83_name(fname, new_entry.name, new_entry.ext);
        new_entry.attributes = 0x20;
        new_entry.file_size = 0;
        dir_set_start_cluster(&new_entry, 0);

        if (dir_create_entry(fs, parent_cluster, &new_entry) != 0) {
            return -1;
        }

        if (dir_find_entry(fs, parent_cluster, fname, &entry) != 0) {
            return -1;
        }
    }

    struct fat32_vfs_file *f = (void *)0;
    for (int i = 0; i < FAT32_MAX_OPEN_FILES; i++) {
        if (!m->files[i].in_use) {
            f = &m->files[i];
            break;
        }
    }
    if (!f) return -1;

    memset(f, 0, sizeof(*f));
    f->fs = fs;
    f->start_cluster = dir_get_start_cluster(&entry);
    f->orig_cluster = f->start_cluster;
    f->dir_cluster = parent_cluster;
    f->size = entry.file_size;
    f->offset = 0;
    f->flags = flags;
    f->dirty = 0;
    f->is_dir = (entry.attributes & 0x10) ? 1 : 0;
    f->in_use = 1;
    f->dir_read_cluster = f->start_cluster;
    f->dir_read_index = 0;

    if ((flags & VFS_O_TRUNC) && !f->is_dir) {
        if (f->start_cluster >= 2) {
            fat_free_chain(fs, f->start_cluster);
            f->start_cluster = 0;
        }
        f->size = 0;
        f->offset = 0;
        f->dirty = 1;
    }

    *file_data = f;
    return 0;
}

static int fat32_vfs_close(void *file_data)
{
    struct fat32_vfs_file *f = (struct fat32_vfs_file *)file_data;
    if (!f) return -1;

    if (f->dirty && !f->is_dir) {

        dir_update_entry(f->fs, f->dir_cluster,
                          f->orig_cluster, f->start_cluster,
                          (uint32_t)f->size);
        f->dirty = 0;
    }

    f->in_use = 0;
    return 0;
}

static int64_t fat32_vfs_read(void *file_data, void *buffer, uint64_t size)
{
    struct fat32_vfs_file *f = (struct fat32_vfs_file *)file_data;
    if (!f || !f->in_use) return -1;

    if (f->offset >= f->size) return 0;
    if (f->offset + size > f->size) {
        size = f->size - f->offset;
    }
    if (size == 0) return 0;

    uint8_t *cbuf = (uint8_t *)kmalloc(f->fs->bytes_per_cluster);
    if (!cbuf) return -1;

    extern int64_t cluster_read_chain(void *fs, uint32_t start, uint64_t offset,
                                       void *buffer, uint64_t size, void *cluster_buf);

    int64_t bytes = cluster_read_chain(f->fs, f->start_cluster,
                                        f->offset, buffer, size, cbuf);
    kfree(cbuf);

    if (bytes > 0) f->offset += bytes;
    return bytes;
}

static int64_t fat32_vfs_write(void *file_data, const void *buffer, uint64_t size)
{
    struct fat32_vfs_file *f = (struct fat32_vfs_file *)file_data;
    if (!f || !f->in_use) return -1;

    if (f->start_cluster < 2) {
        uint32_t cluster = fat_alloc_cluster(f->fs, 0, 2);
        if (cluster == 0) return -1;
        f->start_cluster = cluster;
    }

    if (f->flags & VFS_O_APPEND) {
        f->offset = f->size;
    }

    uint8_t *cbuf = (uint8_t *)kmalloc(f->fs->bytes_per_cluster);
    if (!cbuf) return -1;

    extern int64_t cluster_write_chain(void *fs, uint32_t start, uint64_t offset,
                                        const void *buffer, uint64_t size, void *cluster_buf);

    int64_t bytes = cluster_write_chain(f->fs, f->start_cluster,
                                         f->offset, buffer, size, cbuf);
    kfree(cbuf);

    if (bytes > 0) {
        f->offset += bytes;
        if (f->offset > f->size) f->size = f->offset;
        f->dirty = 1;
    }

    return bytes;
}

static int64_t fat32_vfs_seek(void *file_data, int64_t offset, int whence)
{
    struct fat32_vfs_file *f = (struct fat32_vfs_file *)file_data;
    if (!f || !f->in_use) return -1;

    int64_t new_offset;
    switch (whence) {
        case VFS_SEEK_SET: new_offset = offset; break;
        case VFS_SEEK_CUR: new_offset = (int64_t)f->offset + offset; break;
        case VFS_SEEK_END: new_offset = (int64_t)f->size + offset; break;
        default: return -1;
    }

    if (new_offset < 0) new_offset = 0;
    f->offset = (uint64_t)new_offset;
    return new_offset;
}

static int fat32_vfs_stat(void *fs_data, const char *path, struct vfs_stat *st)
{
    struct fat32_vfs_mount *m = (struct fat32_vfs_mount *)fs_data;
    struct fat32_dir_entry entry;

    if (fat32_resolve_path(&m->fs, path, &entry, (void *)0) != 0) {
        return -1;
    }

    memset(st, 0, sizeof(*st));
    st->type = (entry.attributes & 0x10) ? VFS_DIRECTORY : VFS_FILE;
    st->size = entry.file_size;
    st->inode = dir_get_start_cluster(&entry);

    return 0;
}

static int fat32_vfs_mkdir(void *fs_data, const char *path)
{
    struct fat32_vfs_mount *m = (struct fat32_vfs_mount *)fs_data;
    struct fat32_instance *fs = &m->fs;

    char parent_path[256];
    const char *dirname = path;
    int last_slash = -1;

    for (int i = 0; path[i]; i++) {
        if (path[i] == '/') last_slash = i;
    }

    if (last_slash <= 0) {
        parent_path[0] = '/';
        parent_path[1] = '\0';
        dirname = path;
        if (*dirname == '/') dirname++;
    } else {
        memcpy(parent_path, path, last_slash);
        parent_path[last_slash] = '\0';
        dirname = path + last_slash + 1;
    }

    struct fat32_dir_entry parent_entry;
    uint32_t parent_cluster;
    if (fat32_resolve_path(fs, parent_path, &parent_entry, &parent_cluster) != 0) {
        return -1;
    }

    uint32_t dir_parent_cluster = dir_get_start_cluster(&parent_entry);
    if (dir_parent_cluster < 2) dir_parent_cluster = fs->root_cluster;

    uint32_t new_cluster = fat_alloc_cluster(fs, 0, 2);
    if (new_cluster == 0) return -1;

    uint8_t *cbuf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cbuf) return -1;
    memset(cbuf, 0, fs->bytes_per_cluster);

    struct fat32_dir_entry *entries = (struct fat32_dir_entry *)cbuf;

    memset(entries[0].name, ' ', 8);
    memset(entries[0].ext, ' ', 3);
    entries[0].name[0] = '.';
    entries[0].attributes = 0x10;
    dir_set_start_cluster(&entries[0], new_cluster);

    memset(entries[1].name, ' ', 8);
    memset(entries[1].ext, ' ', 3);
    entries[1].name[0] = '.';
    entries[1].name[1] = '.';
    entries[1].attributes = 0x10;
    dir_set_start_cluster(&entries[1], dir_parent_cluster);

    fat32_write_cluster(fs, new_cluster, cbuf);
    kfree(cbuf);

    struct fat32_dir_entry new_entry;
    memset(&new_entry, 0, sizeof(new_entry));
    fat32_make_83_name(dirname, new_entry.name, new_entry.ext);
    new_entry.attributes = 0x10;
    dir_set_start_cluster(&new_entry, new_cluster);

    return dir_create_entry(fs, dir_parent_cluster, &new_entry);
}

static int fat32_dir_is_empty(struct fat32_instance *fs, uint32_t dir_cluster)
{
    uint8_t *cbuf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cbuf) return 0;
    uint32_t cluster = dir_cluster;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cbuf) != 0) {
            kfree(cbuf);
            return 0;
        }
        uint32_t epc = fs->bytes_per_cluster / 32;
        struct fat32_dir_entry *entries = (struct fat32_dir_entry *)cbuf;
        for (uint32_t i = 0; i < epc; i++) {
            if ((uint8_t)entries[i].name[0] == 0x00) { kfree(cbuf); return 1; }
            if ((uint8_t)entries[i].name[0] == 0xE5) continue;
            if (entries[i].attributes == 0x0F) continue;
            if (entries[i].name[0] == '.' && entries[i].name[1] == ' ') continue;
            if (entries[i].name[0] == '.' && entries[i].name[1] == '.' && entries[i].name[2] == ' ') continue;
            kfree(cbuf);
            return 0;
        }
        cluster = fat_read_entry(fs, cluster);
    }
    kfree(cbuf);
    return 1;
}

static int fat32_vfs_unlink(void *fs_data, const char *path)
{
    struct fat32_vfs_mount *m = (struct fat32_vfs_mount *)fs_data;
    struct fat32_instance *fs = &m->fs;

    struct fat32_dir_entry entry;
    uint32_t parent_cluster = fs->root_cluster;

    if (fat32_resolve_path(fs, path, &entry, &parent_cluster) != 0) {
        return -1;
    }

    if (entry.attributes & 0x10) {
        uint32_t dc = dir_get_start_cluster(&entry);
        if (!fat32_dir_is_empty(fs, dc)) return -1;
    }

    uint32_t start = dir_get_start_cluster(&entry);
    if (start >= 2) {
        fat_free_chain(fs, start);
    }

    const char *fname = path;
    for (const char *p = path; *p; p++) {
        if (*p == '/') fname = p + 1;
    }

    return dir_delete_entry(fs, parent_cluster, fname);
}

int fat32_vfs_rename_impl(void *fs_data, const char *oldp, const char *newp)
{
    struct fat32_vfs_mount *m = (struct fat32_vfs_mount *)fs_data;
    struct fat32_instance *fs = &m->fs;

    struct fat32_dir_entry old_entry;
    uint32_t old_parent = fs->root_cluster;

    if (fat32_resolve_path(fs, oldp, &old_entry, &old_parent) != 0) {
        return -1;
    }

    struct fat32_dir_entry test;
    uint32_t new_parent = fs->root_cluster;
    if (fat32_resolve_path(fs, newp, &test, &new_parent) == 0) {
        if (test.attributes & 0x10) return -1;
        uint32_t tc = dir_get_start_cluster(&test);
        if (tc >= 2) fat_free_chain(fs, tc);
        const char *nfname = newp;
        for (const char *p = newp; *p; p++) {
            if (*p == '/') nfname = p + 1;
        }
        dir_delete_entry(fs, new_parent, nfname);
    }

    char new_parent_path[256];
    const char *new_fname = newp;
    int last_slash = -1;
    for (int i = 0; newp[i]; i++) {
        if (newp[i] == '/') last_slash = i;
    }

    if (last_slash <= 0) {
        new_parent_path[0] = '/';
        new_parent_path[1] = '\0';
        new_fname = newp;
        if (*new_fname == '/') new_fname++;
    } else {
        memcpy(new_parent_path, newp, last_slash);
        new_parent_path[last_slash] = '\0';
        new_fname = newp + last_slash + 1;
    }

    struct fat32_dir_entry parent_entry;
    uint32_t pp;
    if (fat32_resolve_path(fs, new_parent_path, &parent_entry, &pp) != 0) {
        return -1;
    }
    uint32_t dest_dir = dir_get_start_cluster(&parent_entry);
    if (dest_dir < 2) dest_dir = fs->root_cluster;

    struct fat32_dir_entry new_entry;
    memcpy(&new_entry, &old_entry, sizeof(new_entry));
    fat32_make_83_name(new_fname, new_entry.name, new_entry.ext);

    if (dir_create_entry(fs, dest_dir, &new_entry) != 0) {
        return -1;
    }

    const char *old_fname = oldp;
    for (const char *p = oldp; *p; p++) {
        if (*p == '/') old_fname = p + 1;
    }
    dir_delete_entry(fs, old_parent, old_fname);

    return 0;
}

static int fat32_vfs_readdir(void *file_data, struct vfs_dirent *entry)
{
    struct fat32_vfs_file *f = (struct fat32_vfs_file *)file_data;
    if (!f || !f->in_use || !f->is_dir) return -1;

    struct fat32_instance *fs = f->fs;
    uint32_t cluster = f->dir_read_cluster;
    uint32_t idx = f->dir_read_index;

    uint8_t *cbuf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cbuf) return -1;

    uint32_t entries_per_cluster = fs->bytes_per_cluster / 32;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cbuf) != 0) {
            kfree(cbuf);
            return -1;
        }

        struct fat32_dir_entry *dir_entries = (struct fat32_dir_entry *)cbuf;

        while (idx < entries_per_cluster) {
            struct fat32_dir_entry *de = &dir_entries[idx];
            idx++;

            if ((uint8_t)de->name[0] == 0x00) {

                kfree(cbuf);
                f->dir_read_cluster = cluster;
                f->dir_read_index = idx;
                return -1;
            }
            if ((uint8_t)de->name[0] == 0xE5) continue;
            if (de->attributes == 0x0F) continue;
            if (de->attributes & 0x08) continue;

            int pos = 0;
            for (int i = 0; i < 8 && de->name[i] != ' '; i++)
                entry->name[pos++] = de->name[i];
            if (de->ext[0] != ' ') {
                entry->name[pos++] = '.';
                for (int i = 0; i < 3 && de->ext[i] != ' '; i++)
                    entry->name[pos++] = de->ext[i];
            }
            entry->name[pos] = '\0';

            entry->type = (de->attributes & 0x10) ? VFS_DIRECTORY : VFS_FILE;
            entry->inode = dir_get_start_cluster(de);
            entry->size = de->file_size;

            f->dir_read_cluster = cluster;
            f->dir_read_index = idx;

            kfree(cbuf);
            return 0;
        }

        cluster = fat_read_entry(fs, cluster);
        idx = 0;
    }

    f->dir_read_cluster = cluster;
    f->dir_read_index = idx;
    kfree(cbuf);
    return -1;
}

static int fat32_vfs_sync(void *fs_data)
{
    struct fat32_vfs_mount *m = (struct fat32_vfs_mount *)fs_data;

    for (int i = 0; i < FAT32_MAX_OPEN_FILES; i++) {
        struct fat32_vfs_file *f = &m->files[i];
        if (f->in_use && f->dirty && !f->is_dir) {
            dir_update_entry(f->fs, f->dir_cluster,
                              f->orig_cluster, f->start_cluster,
                              (uint32_t)f->size);
            f->dirty = 0;
        }
    }

    extern void buffer_cache_flush(void *write_fn);
    buffer_cache_flush((void *)0);

    struct block_device *dev = (struct block_device *)m->fs.device;
    if (dev && dev->flush) {
        dev->flush(dev->dev_data);
    }

    return 0;
}

static int fat32_vfs_probe(void *device)
{

    extern int block_cache_read(void *, uint64_t, uint32_t, void *);
    extern int block_cache_write(void *, uint64_t, uint32_t, const void *);
    fat32_set_block_ops((block_read_fn)block_cache_read,
                         (block_write_fn)block_cache_write);
    return fat32_probe(device);
}

static int fat32_vfs_mount_cb(void *device, void **fs_data_out)
{
    extern int block_cache_read(void *, uint64_t, uint32_t, void *);
    extern int block_cache_write(void *, uint64_t, uint32_t, const void *);

    struct fat32_vfs_mount *m = (struct fat32_vfs_mount *)kmalloc(sizeof(*m));
    if (!m) return -1;

    memset(m, 0, sizeof(*m));

    fat32_set_block_ops((block_read_fn)block_cache_read,
                         (block_write_fn)block_cache_write);

    if (fat32_mount(device, &m->fs) != 0) {
        kfree(m);
        return -1;
    }

    *fs_data_out = m;
    return 0;
}

static int fat32_vfs_unmount_cb(void *fs_data)
{
    if (fs_data) {
        fat32_vfs_sync(fs_data);
        kfree(fs_data);
    }
    return 0;
}

struct fs_operations *fat32_vfs_get_ops(void)
{
    return &fat32_ops;
}

void fat32_register(void)
{
    extern int fs_register_full(const char *name,
                                 int (*probe)(void *),
                                 int (*mount_fn)(void *, void **),
                                 int (*unmount_fn)(void *),
                                 struct fs_operations *ops);
    fs_register_full("fat32", fat32_vfs_probe, fat32_vfs_mount_cb,
                      fat32_vfs_unmount_cb, &fat32_ops);
}
