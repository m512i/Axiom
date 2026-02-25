#include <types.h>
#include <string.h>

struct bitmap_allocator {
    uint8_t  *data;
    uint64_t  total_bits;
    uint64_t  used_bits;
    uint64_t  hint;
};

void bitmap_alloc_init(struct bitmap_allocator *bm, uint8_t *data,
                       uint64_t total_bits, int initial_state)
{
    bm->data       = data;
    bm->total_bits = total_bits;
    bm->hint       = 0;

    uint64_t bytes = (total_bits + 7) / 8;
    if (initial_state) {
        memset(data, 0xFF, bytes);
        bm->used_bits = total_bits;
    } else {
        memset(data, 0x00, bytes);
        bm->used_bits = 0;
    }
}

void bitmap_alloc_set(struct bitmap_allocator *bm, uint64_t index)
{
    if (index >= bm->total_bits) return;

    uint64_t byte_idx = index / 8;
    uint8_t  bit_mask = 1 << (index % 8);

    if (!(bm->data[byte_idx] & bit_mask)) {
        bm->data[byte_idx] |= bit_mask;
        bm->used_bits++;
    }
}

void bitmap_alloc_clear(struct bitmap_allocator *bm, uint64_t index)
{
    if (index >= bm->total_bits) return;

    uint64_t byte_idx = index / 8;
    uint8_t  bit_mask = 1 << (index % 8);

    if (bm->data[byte_idx] & bit_mask) {
        bm->data[byte_idx] &= ~bit_mask;
        bm->used_bits--;
    }
}

int bitmap_alloc_test(const struct bitmap_allocator *bm, uint64_t index)
{
    if (index >= bm->total_bits) return 1;

    uint64_t byte_idx = index / 8;
    uint8_t  bit_mask = 1 << (index % 8);

    return (bm->data[byte_idx] & bit_mask) ? 1 : 0;
}

uint64_t bitmap_alloc_find_free(struct bitmap_allocator *bm)
{

    for (uint64_t i = bm->hint; i < bm->total_bits; i++) {
        if (!bitmap_alloc_test(bm, i)) {
            bm->hint = i + 1;
            return i;
        }
    }

    for (uint64_t i = 0; i < bm->hint && i < bm->total_bits; i++) {
        if (!bitmap_alloc_test(bm, i)) {
            bm->hint = i + 1;
            return i;
        }
    }

    return (uint64_t)-1;
}

uint64_t bitmap_alloc_find_contiguous(struct bitmap_allocator *bm, uint64_t count)
{
    uint64_t consecutive = 0;
    uint64_t start = 0;

    for (uint64_t i = 0; i < bm->total_bits; i++) {
        if (!bitmap_alloc_test(bm, i)) {
            if (consecutive == 0) start = i;
            consecutive++;
            if (consecutive == count) {
                bm->hint = start + count;
                return start;
            }
        } else {
            consecutive = 0;
        }
    }

    return (uint64_t)-1;
}

uint64_t bitmap_alloc_alloc(struct bitmap_allocator *bm)
{
    uint64_t index = bitmap_alloc_find_free(bm);
    if (index != (uint64_t)-1) {
        bitmap_alloc_set(bm, index);
    }
    return index;
}

void bitmap_alloc_free(struct bitmap_allocator *bm, uint64_t index)
{
    bitmap_alloc_clear(bm, index);
    if (index < bm->hint) {
        bm->hint = index;
    }
}

uint64_t bitmap_alloc_get_used(const struct bitmap_allocator *bm)
{
    return bm->used_bits;
}

uint64_t bitmap_alloc_get_free(const struct bitmap_allocator *bm)
{
    return bm->total_bits - bm->used_bits;
}
