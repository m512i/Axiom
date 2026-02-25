#include <fat32.h>
#include <types.h>
#include <string.h>
#include <mm.h>

struct fat32_lfn_entry {
    uint8_t  order;
    uint16_t name1[5];
    uint8_t  attributes;
    uint8_t  type;
    uint8_t  checksum;
    uint16_t name2[6];
    uint16_t first_cluster;
    uint16_t name3[2];
} __attribute__((packed));

#define ATTR_READ_ONLY  0x01
#define ATTR_HIDDEN     0x02
#define ATTR_SYSTEM     0x04
#define ATTR_VOLUME_ID  0x08
#define ATTR_DIRECTORY  0x10
#define ATTR_ARCHIVE    0x20
#define ATTR_LFN        0x0F

#define DIR_ENTRY_FREE      0xE5
#define DIR_ENTRY_END       0x00
#define DIR_ENTRY_KANJI     0x05

uint32_t dir_get_start_cluster(const struct fat32_dir_entry *entry)
{
    return ((uint32_t)entry->first_cluster_high << 16) | entry->first_cluster_low;
}

void dir_set_start_cluster(struct fat32_dir_entry *entry, uint32_t cluster)
{
    entry->first_cluster_high = (uint16_t)((cluster >> 16) & 0xFFFF);
    entry->first_cluster_low  = (uint16_t)(cluster & 0xFFFF);
}

static int dir_name_match(const struct fat32_dir_entry *entry, const char *name)
{
    char entry_name[13];
    int pos = 0;

    for (int i = 0; i < 8; i++) {
        if (entry->name[i] != ' ') {
            entry_name[pos++] = entry->name[i];
        }
    }

    if (entry->ext[0] != ' ') {
        entry_name[pos++] = '.';
        for (int i = 0; i < 3; i++) {
            if (entry->ext[i] != ' ') {
                entry_name[pos++] = entry->ext[i];
            }
        }
    }

    entry_name[pos] = '\0';

    int i = 0;
    while (entry_name[i] && name[i]) {
        char a = entry_name[i];
        char b = name[i];
        if (a >= 'a' && a <= 'z') a -= 32;
        if (b >= 'a' && b <= 'z') b -= 32;
        if (a != b) return 0;
        i++;
    }

    return (entry_name[i] == '\0' && name[i] == '\0');
}

int dir_find_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                    const char *name, struct fat32_dir_entry *result)
{
    uint8_t *cluster_buf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cluster_buf) return -1;
    uint32_t cluster = dir_cluster;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buf) != 0) {
            kfree(cluster_buf);
            return -1;
        }

        uint32_t entries_per_cluster = fs->bytes_per_cluster / 32;
        struct fat32_dir_entry *entries = (struct fat32_dir_entry *)cluster_buf;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {

            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_END) {
                kfree(cluster_buf);
                return -1;
            }

            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_FREE) continue;

            if (entries[i].attributes == ATTR_LFN) continue;

            if (entries[i].attributes & ATTR_VOLUME_ID) continue;

            if (dir_name_match(&entries[i], name)) {
                memcpy(result, &entries[i], sizeof(struct fat32_dir_entry));
                kfree(cluster_buf);
                return 0;
            }
        }

        cluster = fat_read_entry(fs, cluster);
    }

    kfree(cluster_buf);
    return -1;
}

int dir_enumerate(struct fat32_instance *fs, uint32_t dir_cluster,
                   void (*callback)(const struct fat32_dir_entry *entry, void *ctx),
                   void *ctx)
{
    uint8_t *cluster_buf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cluster_buf) return -1;
    uint32_t cluster = dir_cluster;
    int count = 0;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buf) != 0) {
            kfree(cluster_buf);
            return -1;
        }

        uint32_t entries_per_cluster = fs->bytes_per_cluster / 32;
        struct fat32_dir_entry *entries = (struct fat32_dir_entry *)cluster_buf;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {
            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_END) {
                kfree(cluster_buf);
                return count;
            }
            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_FREE) continue;
            if (entries[i].attributes == ATTR_LFN) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;

            callback(&entries[i], ctx);
            count++;
        }

        cluster = fat_read_entry(fs, cluster);
    }

    kfree(cluster_buf);
    return count;
}

int dir_update_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                      uint32_t old_cluster, uint32_t new_cluster,
                      uint32_t new_size)
{
    uint8_t *cluster_buf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cluster_buf) return -1;
    uint32_t cluster = dir_cluster;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buf) != 0) {
            kfree(cluster_buf);
            return -1;
        }

        uint32_t entries_per_cluster = fs->bytes_per_cluster / 32;
        struct fat32_dir_entry *entries = (struct fat32_dir_entry *)cluster_buf;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {
            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_END) {
                kfree(cluster_buf);
                return -1;
            }
            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_FREE) continue;
            if (entries[i].attributes == ATTR_LFN) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;

            uint32_t ec = dir_get_start_cluster(&entries[i]);
            if (ec == old_cluster) {
                entries[i].file_size = new_size;
                dir_set_start_cluster(&entries[i], new_cluster);
                int ret = fat32_write_cluster(fs, cluster, cluster_buf);
                kfree(cluster_buf);
                return ret;
            }
        }

        cluster = fat_read_entry(fs, cluster);
    }

    kfree(cluster_buf);
    return -1;
}

int dir_delete_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                      const char *name)
{
    uint8_t *cluster_buf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cluster_buf) return -1;
    uint32_t cluster = dir_cluster;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buf) != 0) {
            kfree(cluster_buf);
            return -1;
        }

        uint32_t entries_per_cluster = fs->bytes_per_cluster / 32;
        struct fat32_dir_entry *entries = (struct fat32_dir_entry *)cluster_buf;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {
            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_END) {
                kfree(cluster_buf);
                return -1;
            }
            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_FREE) continue;
            if (entries[i].attributes == ATTR_LFN) continue;
            if (entries[i].attributes & ATTR_VOLUME_ID) continue;

            if (dir_name_match(&entries[i], name)) {
                entries[i].name[0] = (char)DIR_ENTRY_FREE;
                int ret = fat32_write_cluster(fs, cluster, cluster_buf);
                kfree(cluster_buf);
                return ret;
            }
        }

        cluster = fat_read_entry(fs, cluster);
    }

    kfree(cluster_buf);
    return -1;
}

int dir_create_entry(struct fat32_instance *fs, uint32_t dir_cluster,
                      const struct fat32_dir_entry *new_entry)
{
    uint8_t *cluster_buf = (uint8_t *)kmalloc(fs->bytes_per_cluster);
    if (!cluster_buf) return -1;
    uint32_t cluster = dir_cluster;
    uint32_t prev_cluster = 0;

    while (!fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buf) != 0) {
            kfree(cluster_buf);
            return -1;
        }

        uint32_t entries_per_cluster = fs->bytes_per_cluster / 32;
        struct fat32_dir_entry *entries = (struct fat32_dir_entry *)cluster_buf;

        for (uint32_t i = 0; i < entries_per_cluster; i++) {
            if ((uint8_t)entries[i].name[0] == DIR_ENTRY_END ||
                (uint8_t)entries[i].name[0] == DIR_ENTRY_FREE) {
                memcpy(&entries[i], new_entry, sizeof(struct fat32_dir_entry));
                int ret = fat32_write_cluster(fs, cluster, cluster_buf);
                kfree(cluster_buf);
                return ret;
            }
        }

        prev_cluster = cluster;
        cluster = fat_read_entry(fs, cluster);
    }

    uint32_t new_cluster = fat_alloc_cluster(fs, prev_cluster, prev_cluster + 1);
    if (new_cluster == 0) {
        kfree(cluster_buf);
        return -1;
    }

    memset(cluster_buf, 0, fs->bytes_per_cluster);
    memcpy(cluster_buf, new_entry, sizeof(struct fat32_dir_entry));

    int ret = fat32_write_cluster(fs, new_cluster, cluster_buf);
    kfree(cluster_buf);
    return ret;
}
