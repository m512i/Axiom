#include <fat32.h>
#include <types.h>
#include <string.h>
#include <mm.h>

struct fat32_instance;
struct fat32_dir_entry;

struct fat32_file {
    struct fat32_instance *fs;
    uint32_t start_cluster;
    uint32_t current_cluster;
    uint32_t cluster_index;
    uint64_t offset;
    uint64_t size;
    int      flags;
    int      dirty;
    uint32_t dir_cluster;
    uint32_t dir_entry_index;
};

extern int64_t cluster_read_chain(void *fs, uint32_t start, uint64_t offset,
                                   void *buffer, uint64_t size, void *cluster_buf);
extern int64_t cluster_write_chain(void *fs, uint32_t start, uint64_t offset,
                                    const void *buffer, uint64_t size, void *cluster_buf);
extern uint32_t cluster_get_nth(void *fs, uint32_t start, uint32_t n);

int fat32_file_open(struct fat32_instance *fs, struct fat32_dir_entry *entry,
                     int flags, struct fat32_file *file)
{
    file->fs = fs;
    file->start_cluster = ((uint32_t)entry->first_cluster_high << 16) |
                           entry->first_cluster_low;
    file->current_cluster = file->start_cluster;
    file->cluster_index = 0;
    file->offset = 0;
    file->size = entry->file_size;
    file->flags = flags;
    file->dirty = 0;

    return 0;
}

int64_t fat32_file_read(struct fat32_file *file, void *buffer, uint64_t size)
{
    if (!file || !buffer) return -1;

    if (file->offset >= file->size) return 0;
    if (file->offset + size > file->size) {
        size = file->size - file->offset;
    }

    uint8_t *cbuf = (uint8_t *)kmalloc(file->fs->bytes_per_cluster);
    if (!cbuf) return -1;

    int64_t bytes = cluster_read_chain(file->fs, file->start_cluster,
                                        file->offset, buffer, size,
                                        cbuf);
    kfree(cbuf);
    if (bytes > 0) {
        file->offset += bytes;
    }

    return bytes;
}

extern uint32_t fat_alloc_cluster(struct fat32_instance *fs, uint32_t prev, uint32_t hint);

int64_t fat32_file_write(struct fat32_file *file, const void *buffer, uint64_t size)
{
    if (!file || !buffer) return -1;

    if (file->start_cluster < 2) {
        uint32_t cluster = fat_alloc_cluster(file->fs, 0, 2);
        if (cluster == 0) return -1;
        file->start_cluster = cluster;
        file->current_cluster = cluster;
    }

    uint8_t *cbuf = (uint8_t *)kmalloc(file->fs->bytes_per_cluster);
    if (!cbuf) return -1;

    int64_t bytes = cluster_write_chain(file->fs, file->start_cluster,
                                         file->offset, buffer, size,
                                         cbuf);
    kfree(cbuf);
    if (bytes > 0) {
        file->offset += bytes;
        if (file->offset > file->size) {
            file->size = file->offset;
        }
        file->dirty = 1;
    }

    return bytes;
}

int64_t fat32_file_seek(struct fat32_file *file, int64_t offset, int whence)
{
    if (!file) return -1;

    int64_t new_offset;

    switch (whence) {
        case 0:
            new_offset = offset;
            break;
        case 1:
            new_offset = (int64_t)file->offset + offset;
            break;
        case 2:
            new_offset = (int64_t)file->size + offset;
            break;
        default:
            return -1;
    }

    if (new_offset < 0) new_offset = 0;
    if ((uint64_t)new_offset > file->size) new_offset = (int64_t)file->size;

    file->offset = (uint64_t)new_offset;

    return new_offset;
}

int fat32_file_close(struct fat32_file *file)
{
    if (!file) return -1;

    if (file->dirty) {

        file->dirty = 0;
    }

    file->fs = (void *)0;
    file->start_cluster = 0;
    file->offset = 0;
    file->size = 0;

    return 0;
}

uint64_t fat32_file_get_size(const struct fat32_file *file)
{
    return file ? file->size : 0;
}

uint64_t fat32_file_get_offset(const struct fat32_file *file)
{
    return file ? file->offset : 0;
}
