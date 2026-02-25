#include <mm.h>
#include <types.h>
#include <printf.h>
#include <string.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST_ASSERT(cond, msg) do { \
    if (cond) { tests_passed++; } \
    else { tests_failed++; kprintf("  FAIL: %s\n", msg); } \
} while (0)

static void test_heap_basic(void)
{
    kprintf("  test_heap_basic...\n");

    void *p1 = kmalloc(64);
    TEST_ASSERT(p1 != NULL, "kmalloc(64) should succeed");

    void *p2 = kmalloc(128);
    TEST_ASSERT(p2 != NULL, "kmalloc(128) should succeed");
    TEST_ASSERT(p2 != p1, "Different allocations should not overlap");

    memset(p1, 0xAA, 64);
    memset(p2, 0xBB, 128);

    uint8_t *b1 = (uint8_t *)p1;
    uint8_t *b2 = (uint8_t *)p2;
    int ok1 = 1, ok2 = 1;
    for (int i = 0; i < 64; i++) { if (b1[i] != 0xAA) ok1 = 0; }
    for (int i = 0; i < 128; i++) { if (b2[i] != 0xBB) ok2 = 0; }
    TEST_ASSERT(ok1, "First allocation data should be intact");
    TEST_ASSERT(ok2, "Second allocation data should be intact");

    kfree(p1);
    kfree(p2);
}

static void test_heap_realloc(void)
{
    kprintf("  test_heap_realloc...\n");

    void *p = kmalloc(32);
    TEST_ASSERT(p != NULL, "Initial allocation should succeed");

    memset(p, 0xCC, 32);

    void *p2 = krealloc(p, 256);
    TEST_ASSERT(p2 != NULL, "krealloc should succeed");

    uint8_t *b = (uint8_t *)p2;
    int ok = 1;
    for (int i = 0; i < 32; i++) { if (b[i] != 0xCC) ok = 0; }
    TEST_ASSERT(ok, "Original data should be preserved after realloc");

    kfree(p2);
}

static void test_heap_alignment(void)
{
    kprintf("  test_heap_alignment...\n");

    for (int i = 0; i < 10; i++) {
        void *p = kmalloc(1 + i * 7);
        TEST_ASSERT(((uint64_t)p & 0x7) == 0,
                    "Allocations should be 8-byte aligned");
        kfree(p);
    }
}

static void test_heap_stress(void)
{
    kprintf("  test_heap_stress...\n");

    void *ptrs[64];
    int count = 0;

    for (int i = 0; i < 64; i++) {
        ptrs[i] = kmalloc(16 + i * 4);
        if (ptrs[i]) count++;
    }
    TEST_ASSERT(count == 64, "All 64 allocations should succeed");

    for (int i = 0; i < 64; i += 2) {
        kfree(ptrs[i]);
        ptrs[i] = NULL;
    }

    for (int i = 0; i < 64; i += 2) {
        ptrs[i] = kmalloc(32);
        TEST_ASSERT(ptrs[i] != NULL, "Re-allocation should succeed");
    }

    for (int i = 0; i < 64; i++) {
        if (ptrs[i]) kfree(ptrs[i]);
    }
}

void test_heap_run(void)
{
    kprintf("[TEST] Kernel Heap\n");

    tests_passed = 0;
    tests_failed = 0;

    test_heap_basic();
    test_heap_realloc();
    test_heap_alignment();
    test_heap_stress();

    kprintf("[TEST] Heap: %d passed, %d failed\n\n",
            tests_passed, tests_failed);
}
