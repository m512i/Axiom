#include <types.h>
#include <printf.h>

extern void test_string_run(void);
extern void test_pmm_run(void);
extern void test_heap_run(void);
extern void test_bitmap_run(void);
extern void test_vfs_run(void);

void run_all_tests(void)
{
    kprintf("\n");
    kprintf("========================================\n");
    kprintf("  Axiom OS - Kernel Test Suite\n");
    kprintf("========================================\n\n");

    test_string_run();
    test_bitmap_run();
    test_pmm_run();
    test_heap_run();
    test_vfs_run();

    kprintf("========================================\n");
    kprintf("  All test suites completed.\n");
    kprintf("========================================\n\n");
}
