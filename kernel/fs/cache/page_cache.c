#include <types.h>
#include <string.h>

#define PAGE_CACHE_SIZE     128
#define PAGE_SIZE           4096ULL

struct page_cache_entry {
    uint64_t file_id;
    uint64_t page_offset;
    uint64_t phys_page;
    int      valid;
    int      dirty;
    int      ref_count;
    uint64_t access_time;
};

static struct page_cache_entry page_cache[PAGE_CACHE_SIZE];
static uint64_t pc_access_counter = 0;

void page_cache_init(void)
{
    memset(page_cache, 0, sizeof(page_cache));
}

uint64_t page_cache_lookup(uint64_t file_id, uint64_t offset)
{
    uint64_t page_offset = offset & ~(PAGE_SIZE - 1);

    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (page_cache[i].valid &&
            page_cache[i].file_id == file_id &&
            page_cache[i].page_offset == page_offset) {
            page_cache[i].ref_count++;
            page_cache[i].access_time = ++pc_access_counter;
            return page_cache[i].phys_page;
        }
    }

    return 0;
}

int page_cache_insert(uint64_t file_id, uint64_t offset, uint64_t phys_page)
{
    uint64_t page_offset = offset & ~(PAGE_SIZE - 1);

    int best = -1;
    uint64_t oldest = (uint64_t)-1;

    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (!page_cache[i].valid) {
            best = i;
            break;
        }
        if (page_cache[i].ref_count == 0 &&
            page_cache[i].access_time < oldest) {
            oldest = page_cache[i].access_time;
            best = i;
        }
    }

    if (best < 0) return -1;

    if (page_cache[best].valid && page_cache[best].dirty) {

        page_cache[best].dirty = 0;
    }

    page_cache[best].file_id     = file_id;
    page_cache[best].page_offset = page_offset;
    page_cache[best].phys_page   = phys_page;
    page_cache[best].valid       = 1;
    page_cache[best].dirty       = 0;
    page_cache[best].ref_count   = 1;
    page_cache[best].access_time = ++pc_access_counter;

    return 0;
}

void page_cache_release(uint64_t file_id, uint64_t offset)
{
    uint64_t page_offset = offset & ~(PAGE_SIZE - 1);

    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (page_cache[i].valid &&
            page_cache[i].file_id == file_id &&
            page_cache[i].page_offset == page_offset) {
            if (page_cache[i].ref_count > 0) {
                page_cache[i].ref_count--;
            }
            return;
        }
    }
}

void page_cache_mark_dirty(uint64_t file_id, uint64_t offset)
{
    uint64_t page_offset = offset & ~(PAGE_SIZE - 1);

    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (page_cache[i].valid &&
            page_cache[i].file_id == file_id &&
            page_cache[i].page_offset == page_offset) {
            page_cache[i].dirty = 1;
            return;
        }
    }
}

void page_cache_invalidate_file(uint64_t file_id)
{
    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (page_cache[i].valid && page_cache[i].file_id == file_id) {
            if (page_cache[i].dirty) {

                page_cache[i].dirty = 0;
            }
            page_cache[i].valid = 0;
            page_cache[i].ref_count = 0;
        }
    }
}

int page_cache_flush_all(void)
{
    int flushed = 0;
    for (int i = 0; i < PAGE_CACHE_SIZE; i++) {
        if (page_cache[i].valid && page_cache[i].dirty) {

            page_cache[i].dirty = 0;
            flushed++;
        }
    }
    return flushed;
}
