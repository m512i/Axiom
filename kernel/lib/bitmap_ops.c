#include <types.h>

void bitmap_set(uint8_t *bitmap, uint64_t bit)
{
    bitmap[bit / 8] |= (1 << (bit % 8));
}

void bitmap_clear(uint8_t *bitmap, uint64_t bit)
{
    bitmap[bit / 8] &= ~(1 << (bit % 8));
}

int bitmap_test(const uint8_t *bitmap, uint64_t bit)
{
    return (bitmap[bit / 8] >> (bit % 8)) & 1;
}

void bitmap_toggle(uint8_t *bitmap, uint64_t bit)
{
    bitmap[bit / 8] ^= (1 << (bit % 8));
}

void bitmap_set_range(uint8_t *bitmap, uint64_t start, uint64_t count)
{
    for (uint64_t i = 0; i < count; i++) {
        bitmap_set(bitmap, start + i);
    }
}

void bitmap_clear_range(uint8_t *bitmap, uint64_t start, uint64_t count)
{
    for (uint64_t i = 0; i < count; i++) {
        bitmap_clear(bitmap, start + i);
    }
}

uint64_t bitmap_find_first_zero(const uint8_t *bitmap, uint64_t total_bits)
{
    uint64_t bytes = total_bits / 8;

    for (uint64_t i = 0; i < bytes; i++) {
        if (bitmap[i] != 0xFF) {
            for (int bit = 0; bit < 8; bit++) {
                uint64_t idx = i * 8 + bit;
                if (idx >= total_bits) return (uint64_t)-1;
                if (!bitmap_test(bitmap, idx)) return idx;
            }
        }
    }

    for (uint64_t i = bytes * 8; i < total_bits; i++) {
        if (!bitmap_test(bitmap, i)) return i;
    }

    return (uint64_t)-1;
}

uint64_t bitmap_find_first_set(const uint8_t *bitmap, uint64_t total_bits)
{
    uint64_t bytes = total_bits / 8;

    for (uint64_t i = 0; i < bytes; i++) {
        if (bitmap[i] != 0x00) {
            for (int bit = 0; bit < 8; bit++) {
                uint64_t idx = i * 8 + bit;
                if (idx >= total_bits) return (uint64_t)-1;
                if (bitmap_test(bitmap, idx)) return idx;
            }
        }
    }

    for (uint64_t i = bytes * 8; i < total_bits; i++) {
        if (bitmap_test(bitmap, i)) return i;
    }

    return (uint64_t)-1;
}

uint64_t bitmap_find_contiguous_zeros(const uint8_t *bitmap, uint64_t total_bits,
                                       uint64_t count)
{
    uint64_t consecutive = 0;
    uint64_t start = 0;

    for (uint64_t i = 0; i < total_bits; i++) {
        if (!bitmap_test(bitmap, i)) {
            if (consecutive == 0) start = i;
            consecutive++;
            if (consecutive == count) return start;
        } else {
            consecutive = 0;
        }
    }

    return (uint64_t)-1;
}

uint64_t bitmap_count_set(const uint8_t *bitmap, uint64_t total_bits)
{
    uint64_t count = 0;
    uint64_t bytes = total_bits / 8;

    for (uint64_t i = 0; i < bytes; i++) {
        uint8_t b = bitmap[i];

        while (b) {
            b &= b - 1;
            count++;
        }
    }

    for (uint64_t i = bytes * 8; i < total_bits; i++) {
        if (bitmap_test(bitmap, i)) count++;
    }

    return count;
}

uint64_t bitmap_count_clear(const uint8_t *bitmap, uint64_t total_bits)
{
    return total_bits - bitmap_count_set(bitmap, total_bits);
}
