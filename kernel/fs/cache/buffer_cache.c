#include <types.h>
#include <string.h>
#include <printf.h>

#define CACHE_SIZE      256
#define HASH_BUCKETS    64
#define BLOCK_SIZE_MAX  4096

typedef int (*block_write_fn)(void *device, uint64_t lba, uint32_t count, const void *buffer);
typedef int (*block_read_fn)(void *device, uint64_t lba, uint32_t count, void *buffer);

struct buffer_entry {
    uint64_t block_num;
    void     *device;
    uint8_t  data[BLOCK_SIZE_MAX];
    uint32_t block_size;
    int      valid;
    int      dirty;
    int      ref_count;
    uint64_t access_time;
    block_write_fn write_fn;
    int      hash_next;
    int      lru_prev;
    int      lru_next;
};

static struct buffer_entry cache[CACHE_SIZE];
static int hash_table[HASH_BUCKETS];
static int lru_head = -1;
static int lru_tail = -1;
static uint64_t access_counter = 0;

static uint32_t cache_hash(void *device, uint64_t block)
{
    uint64_t key = (uint64_t)(uintptr_t)device ^ block;
    return (uint32_t)(key % HASH_BUCKETS);
}

static void lru_remove(int idx)
{
    struct buffer_entry *e = &cache[idx];
    if (e->lru_prev >= 0) cache[e->lru_prev].lru_next = e->lru_next;
    else lru_head = e->lru_next;
    if (e->lru_next >= 0) cache[e->lru_next].lru_prev = e->lru_prev;
    else lru_tail = e->lru_prev;
    e->lru_prev = -1;
    e->lru_next = -1;
}

static void lru_push_front(int idx)
{
    struct buffer_entry *e = &cache[idx];
    e->lru_prev = -1;
    e->lru_next = lru_head;
    if (lru_head >= 0) cache[lru_head].lru_prev = idx;
    lru_head = idx;
    if (lru_tail < 0) lru_tail = idx;
}

void buffer_cache_init(void)
{
    for (int i = 0; i < CACHE_SIZE; i++) {
        cache[i].valid = 0;
        cache[i].dirty = 0;
        cache[i].ref_count = 0;
        cache[i].hash_next = -1;
        cache[i].lru_prev = -1;
        cache[i].lru_next = -1;
    }

    for (int i = 0; i < HASH_BUCKETS; i++) {
        hash_table[i] = -1;
    }

    lru_head = 0;
    lru_tail = CACHE_SIZE - 1;
    for (int i = 0; i < CACHE_SIZE; i++) {
        cache[i].lru_prev = i - 1;
        cache[i].lru_next = (i < CACHE_SIZE - 1) ? i + 1 : -1;
    }

    kprintf("Buffer cache: Initialized (%d entries)\n", CACHE_SIZE);
}

static int buffer_cache_find(void *device, uint64_t block)
{
    uint32_t h = cache_hash(device, block);
    int idx = hash_table[h];

    while (idx >= 0) {
        if (cache[idx].valid &&
            cache[idx].device == device &&
            cache[idx].block_num == block) {
            return idx;
        }
        idx = cache[idx].hash_next;
    }

    return -1;
}

static int buffer_cache_evict(void)
{

    int idx = lru_tail;
    while (idx >= 0) {
        if (cache[idx].ref_count == 0) {

            if (cache[idx].dirty && cache[idx].valid && cache[idx].write_fn) {
                uint32_t sectors = cache[idx].block_size / 512;
                cache[idx].write_fn(cache[idx].device, cache[idx].block_num * sectors,
                                    sectors, cache[idx].data);
                cache[idx].dirty = 0;
            }

            if (cache[idx].valid) {
                uint32_t h = cache_hash(cache[idx].device, cache[idx].block_num);
                int *prev_ptr = &hash_table[h];
                while (*prev_ptr >= 0) {
                    if (*prev_ptr == idx) {
                        *prev_ptr = cache[idx].hash_next;
                        break;
                    }
                    prev_ptr = &cache[*prev_ptr].hash_next;
                }
            }

            cache[idx].valid = 0;
            return idx;
        }
        idx = cache[idx].lru_prev;
    }

    return -1;
}

void *buffer_cache_get(void *device, uint64_t block, uint32_t block_size,
                        block_read_fn read_fn, block_write_fn write_fn)
{

    int idx = buffer_cache_find(device, block);
    if (idx >= 0) {
        cache[idx].ref_count++;
        cache[idx].access_time = ++access_counter;
        lru_remove(idx);
        lru_push_front(idx);
        return cache[idx].data;
    }

    idx = buffer_cache_evict();
    if (idx < 0) return (void *)0;

    uint32_t sectors = block_size / 512;
    if (read_fn(device, block * sectors, sectors, cache[idx].data) != 0) {
        return (void *)0;
    }

    cache[idx].block_num = block;
    cache[idx].device = device;
    cache[idx].block_size = block_size;
    cache[idx].valid = 1;
    cache[idx].dirty = 0;
    cache[idx].ref_count = 1;
    cache[idx].access_time = ++access_counter;
    cache[idx].write_fn = write_fn;

    uint32_t h = cache_hash(device, block);
    cache[idx].hash_next = hash_table[h];
    hash_table[h] = idx;

    lru_remove(idx);
    lru_push_front(idx);

    return cache[idx].data;
}

void buffer_cache_release(void *device, uint64_t block)
{
    int idx = buffer_cache_find(device, block);
    if (idx >= 0 && cache[idx].ref_count > 0) {
        cache[idx].ref_count--;
    }
}

void buffer_cache_mark_dirty(void *device, uint64_t block)
{
    int idx = buffer_cache_find(device, block);
    if (idx >= 0) {
        cache[idx].dirty = 1;
    }
}

void buffer_cache_flush(block_write_fn write_fn)
{
    for (int i = 0; i < CACHE_SIZE; i++) {
        if (cache[i].valid && cache[i].dirty) {
            block_write_fn fn = cache[i].write_fn ? cache[i].write_fn : write_fn;
            if (fn) {
                uint32_t sectors = cache[i].block_size / 512;
                if (fn(cache[i].device, cache[i].block_num * sectors,
                       sectors, cache[i].data) == 0) {
                    cache[i].dirty = 0;
                }
            }
        }
    }
}
