#include <types.h>
#include <printf.h>
#include <string.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST_ASSERT(cond, msg) do { \
    if (cond) { tests_passed++; } \
    else { tests_failed++; kprintf("  FAIL: %s\n", msg); } \
} while (0)

extern void     bitmap_set(uint8_t *bitmap, uint64_t bit);
extern void     bitmap_clear(uint8_t *bitmap, uint64_t bit);
extern int      bitmap_test(const uint8_t *bitmap, uint64_t bit);
extern uint64_t bitmap_find_first_zero(const uint8_t *bitmap, uint64_t total_bits);
extern uint64_t bitmap_find_first_set(const uint8_t *bitmap, uint64_t total_bits);
extern uint64_t bitmap_find_contiguous_zeros(const uint8_t *bitmap, uint64_t total_bits, uint64_t count);
extern uint64_t bitmap_count_set(const uint8_t *bitmap, uint64_t total_bits);
extern uint64_t bitmap_count_clear(const uint8_t *bitmap, uint64_t total_bits);

static void test_bitmap_set_clear(void)
{
    kprintf("  test_bitmap_set_clear...\n");
    uint8_t bm[8];
    memset(bm, 0, sizeof(bm));

    bitmap_set(bm, 0);
    TEST_ASSERT(bitmap_test(bm, 0) == 1, "Bit 0 should be set");
    TEST_ASSERT(bitmap_test(bm, 1) == 0, "Bit 1 should be clear");

    bitmap_set(bm, 7);
    TEST_ASSERT(bitmap_test(bm, 7) == 1, "Bit 7 should be set");

    bitmap_set(bm, 63);
    TEST_ASSERT(bitmap_test(bm, 63) == 1, "Bit 63 should be set");

    bitmap_clear(bm, 0);
    TEST_ASSERT(bitmap_test(bm, 0) == 0, "Bit 0 should be cleared");
    TEST_ASSERT(bitmap_test(bm, 7) == 1, "Bit 7 should still be set");
}

static void test_bitmap_find(void)
{
    kprintf("  test_bitmap_find...\n");
    uint8_t bm[8];
    memset(bm, 0, sizeof(bm));

    TEST_ASSERT(bitmap_find_first_zero(bm, 64) == 0, "First zero should be 0");
    TEST_ASSERT(bitmap_find_first_set(bm, 64) == (uint64_t)-1, "No set bits");

    bitmap_set(bm, 5);
    TEST_ASSERT(bitmap_find_first_set(bm, 64) == 5, "First set should be 5");

    bm[0] = 0xFF;
    TEST_ASSERT(bitmap_find_first_zero(bm, 64) == 8, "First zero should be 8");
}

static void test_bitmap_contiguous(void)
{
    kprintf("  test_bitmap_contiguous...\n");
    uint8_t bm[8];
    memset(bm, 0, sizeof(bm));

    bitmap_set(bm, 0);
    bitmap_set(bm, 1);
    bitmap_set(bm, 2);
    bitmap_set(bm, 3);

    uint64_t pos = bitmap_find_contiguous_zeros(bm, 64, 4);
    TEST_ASSERT(pos == 4, "Should find 4 contiguous zeros at position 4");

    pos = bitmap_find_contiguous_zeros(bm, 64, 60);
    TEST_ASSERT(pos == 4, "Should find 60 contiguous zeros at position 4");

    pos = bitmap_find_contiguous_zeros(bm, 64, 61);
    TEST_ASSERT(pos == (uint64_t)-1, "Should not find 61 contiguous zeros");
}

static void test_bitmap_count(void)
{
    kprintf("  test_bitmap_count...\n");
    uint8_t bm[8];
    memset(bm, 0, sizeof(bm));

    TEST_ASSERT(bitmap_count_set(bm, 64) == 0, "No bits set");
    TEST_ASSERT(bitmap_count_clear(bm, 64) == 64, "All bits clear");

    bitmap_set(bm, 0);
    bitmap_set(bm, 10);
    bitmap_set(bm, 63);
    TEST_ASSERT(bitmap_count_set(bm, 64) == 3, "3 bits set");
    TEST_ASSERT(bitmap_count_clear(bm, 64) == 61, "61 bits clear");
}

void test_bitmap_run(void)
{
    kprintf("[TEST] Bitmap Operations\n");
    tests_passed = 0;
    tests_failed = 0;

    test_bitmap_set_clear();
    test_bitmap_find();
    test_bitmap_contiguous();
    test_bitmap_count();

    kprintf("[TEST] Bitmap: %d passed, %d failed\n\n",
            tests_passed, tests_failed);
}
