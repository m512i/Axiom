#include <fat32.h>
#include <types.h>
#include <string.h>

int64_t cluster_read_chain(struct fat32_instance *fs, uint32_t start,
                            uint64_t offset, void *buffer, uint64_t size,
                            void *cluster_buf)
{
    uint32_t cluster_size = fs->bytes_per_cluster;
    uint32_t cluster = start;
    uint64_t bytes_read = 0;

    uint64_t clusters_to_skip = offset / cluster_size;
    uint64_t offset_in_cluster = offset % cluster_size;

    for (uint64_t i = 0; i < clusters_to_skip; i++) {
        if (fat_is_eoc(cluster) || cluster < 2) return bytes_read;
        cluster = fat_read_entry(fs, cluster);
    }

    while (size > 0 && !fat_is_eoc(cluster) && cluster >= 2) {
        if (fat32_read_cluster(fs, cluster, cluster_buf) != 0) {
            return -1;
        }

        uint64_t copy_start = offset_in_cluster;
        uint64_t copy_size = cluster_size - copy_start;
        if (copy_size > size) copy_size = size;

        memcpy((uint8_t *)buffer + bytes_read,
               (uint8_t *)cluster_buf + copy_start, copy_size);

        bytes_read += copy_size;
        size -= copy_size;
        offset_in_cluster = 0;

        cluster = fat_read_entry(fs, cluster);
    }

    return (int64_t)bytes_read;
}

int64_t cluster_write_chain(struct fat32_instance *fs, uint32_t start,
                             uint64_t offset, const void *buffer, uint64_t size,
                             void *cluster_buf)
{
    uint32_t cluster_size = fs->bytes_per_cluster;
    uint32_t cluster = start;
    uint32_t prev_cluster __attribute__((unused)) = 0;
    uint64_t bytes_written = 0;

    uint64_t clusters_to_skip = offset / cluster_size;
    uint64_t offset_in_cluster = offset % cluster_size;

    for (uint64_t i = 0; i < clusters_to_skip; i++) {
        prev_cluster = cluster;
        uint32_t next = fat_read_entry(fs, cluster);
        if (fat_is_eoc(next) || next < 2) {

            next = fat_alloc_cluster(fs, cluster, cluster + 1);
            if (next == 0) return -1;
        }
        cluster = next;
    }

    while (size > 0) {

        if (offset_in_cluster > 0 || size < cluster_size) {
            if (fat32_read_cluster(fs, cluster, cluster_buf) != 0) {
                memset(cluster_buf, 0, cluster_size);
            }
        }

        uint64_t copy_start = offset_in_cluster;
        uint64_t copy_size = cluster_size - copy_start;
        if (copy_size > size) copy_size = size;

        memcpy((uint8_t *)cluster_buf + copy_start,
               (const uint8_t *)buffer + bytes_written, copy_size);

        if (fat32_write_cluster(fs, cluster, cluster_buf) != 0) {
            return -1;
        }

        bytes_written += copy_size;
        size -= copy_size;
        offset_in_cluster = 0;

        if (size > 0) {
            prev_cluster = cluster;
            uint32_t next = fat_read_entry(fs, cluster);
            if (fat_is_eoc(next) || next < 2) {
                next = fat_alloc_cluster(fs, cluster, cluster + 1);
                if (next == 0) return -1;
            }
            cluster = next;
        }
    }

    return (int64_t)bytes_written;
}

uint32_t cluster_get_nth(struct fat32_instance *fs, uint32_t start, uint32_t n)
{
    uint32_t cluster = start;

    for (uint32_t i = 0; i < n; i++) {
        if (fat_is_eoc(cluster) || cluster < 2) return 0;
        cluster = fat_read_entry(fs, cluster);
    }

    return cluster;
}

int cluster_truncate(struct fat32_instance *fs, uint32_t start, uint32_t keep_count)
{
    if (keep_count == 0) {
        return fat_free_chain(fs, start);
    }

    uint32_t cluster = start;
    for (uint32_t i = 0; i < keep_count - 1; i++) {
        uint32_t next = fat_read_entry(fs, cluster);
        if (fat_is_eoc(next) || next < 2) return 0;
        cluster = next;
    }

    uint32_t next = fat_read_entry(fs, cluster);
    fat_write_entry(fs, cluster, 0x0FFFFFFF);

    if (!fat_is_eoc(next) && next >= 2) {
        fat_free_chain(fs, next);
    }

    return 0;
}
