#include <vfs.h>
#include <types.h>
#include <string.h>

#define MAX_DENTRIES    1024
#define MAX_NAME_LEN    255

struct dentry {
    char     name[MAX_NAME_LEN + 1];
    uint64_t inode_num;
    uint32_t parent_index;
    void     *fs_instance;
    uint32_t ref_count;
    int      valid;
};

static struct dentry dentry_cache[MAX_DENTRIES];

void dentry_cache_init(void)
{
    memset(dentry_cache, 0, sizeof(dentry_cache));
}

static struct dentry *dentry_alloc(void)
{
    for (int i = 0; i < MAX_DENTRIES; i++) {
        if (!dentry_cache[i].valid && dentry_cache[i].ref_count == 0) {
            memset(&dentry_cache[i], 0, sizeof(struct dentry));
            dentry_cache[i].valid = 1;
            dentry_cache[i].ref_count = 1;
            return &dentry_cache[i];
        }
    }
    return (struct dentry *)0;
}

struct dentry *dentry_lookup(uint32_t parent_index, const char *name,
                              void *fs_instance)
{
    for (int i = 0; i < MAX_DENTRIES; i++) {
        if (dentry_cache[i].valid &&
            dentry_cache[i].parent_index == parent_index &&
            dentry_cache[i].fs_instance == fs_instance &&
            strcmp(dentry_cache[i].name, name) == 0) {
            dentry_cache[i].ref_count++;
            return &dentry_cache[i];
        }
    }
    return (struct dentry *)0;
}

struct dentry *dentry_add(uint32_t parent_index, const char *name,
                           uint64_t inode_num, void *fs_instance)
{

    struct dentry *existing = dentry_lookup(parent_index, name, fs_instance);
    if (existing) {

        if (existing->ref_count > 0) existing->ref_count--;
        return existing;
    }

    struct dentry *d = dentry_alloc();
    if (!d) return (struct dentry *)0;

    int i = 0;
    while (name[i] && i < MAX_NAME_LEN) {
        d->name[i] = name[i];
        i++;
    }
    d->name[i] = '\0';

    d->inode_num = inode_num;
    d->parent_index = parent_index;
    d->fs_instance = fs_instance;

    return d;
}

void dentry_remove(struct dentry *d)
{
    if (!d) return;
    d->valid = 0;
    d->ref_count = 0;
}

void dentry_put(struct dentry *d)
{
    if (!d) return;
    if (d->ref_count > 0) {
        d->ref_count--;
    }
}

void dentry_invalidate_fs(void *fs_instance)
{
    for (int i = 0; i < MAX_DENTRIES; i++) {
        if (dentry_cache[i].valid &&
            dentry_cache[i].fs_instance == fs_instance) {
            dentry_cache[i].valid = 0;
            dentry_cache[i].ref_count = 0;
        }
    }
}
