#include <mm.h>
#include <types.h>
#include <printf.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST_ASSERT(cond, msg) do { \
    if (cond) { tests_passed++; } \
    else { tests_failed++; kprintf("  FAIL: %s\n", msg); } \
} while (0)

static void test_pmm_alloc_free(void)
{
    kprintf("  test_pmm_alloc_free...\n");

    uint64_t frame1 = pmm_alloc_frame();
    TEST_ASSERT(frame1 != 0, "First allocation should succeed");
    TEST_ASSERT((frame1 & 0xFFF) == 0, "Frame should be page-aligned");

    uint64_t frame2 = pmm_alloc_frame();
    TEST_ASSERT(frame2 != 0, "Second allocation should succeed");
    TEST_ASSERT(frame2 != frame1, "Allocations should return different frames");

    pmm_free_frame(frame1);
    pmm_free_frame(frame2);

    uint64_t frame3 = pmm_alloc_frame();
    TEST_ASSERT(frame3 != 0, "Re-allocation should succeed");
    TEST_ASSERT(frame3 == frame1 || frame3 == frame2,
                "Should reuse a freed frame");

    pmm_free_frame(frame3);
}

static void test_pmm_exhaustion(void)
{
    kprintf("  test_pmm_exhaustion...\n");

    uint64_t free_before = pmm_get_free_frames();
    TEST_ASSERT(free_before > 0, "Should have free frames");

    uint64_t frames[16];
    int allocated = 0;
    for (int i = 0; i < 16; i++) {
        frames[i] = pmm_alloc_frame();
        if (frames[i] != 0) allocated++;
    }

    uint64_t free_after = pmm_get_free_frames();
    TEST_ASSERT(free_after == free_before - allocated,
                "Free count should decrease by allocated amount");

    for (int i = 0; i < allocated; i++) {
        pmm_free_frame(frames[i]);
    }

    uint64_t free_restored = pmm_get_free_frames();
    TEST_ASSERT(free_restored == free_before,
                "Free count should be restored after freeing");
}

static void test_pmm_double_free(void)
{
    kprintf("  test_pmm_double_free...\n");

    uint64_t frame = pmm_alloc_frame();
    TEST_ASSERT(frame != 0, "Allocation should succeed");

    uint64_t free_before = pmm_get_free_frames();
    pmm_free_frame(frame);
    uint64_t free_after = pmm_get_free_frames();
    TEST_ASSERT(free_after == free_before + 1, "Free should increase by 1");

    pmm_free_frame(frame);
    uint64_t free_double = pmm_get_free_frames();
    TEST_ASSERT(free_double == free_after,
                "Double free should not change free count");
}

void test_pmm_run(void)
{
    kprintf("[TEST] Physical Memory Manager\n");

    tests_passed = 0;
    tests_failed = 0;

    test_pmm_alloc_free();
    test_pmm_exhaustion();
    test_pmm_double_free();

    kprintf("[TEST] PMM: %d passed, %d failed\n\n",
            tests_passed, tests_failed);
}
