#include <ktest.h>
#include <types.h>
#include <string.h>
#include <log.h>

extern void *kmalloc(uint64_t size);
extern void  kfree(void *ptr);
extern void *krealloc(void *ptr, uint64_t new_size);
extern uint64_t pmm_alloc_frame(void);
extern void     pmm_free_frame(uint64_t paddr);
extern uint64_t pmm_alloc_frames(uint64_t count);
extern void     pmm_free_frames(uint64_t paddr, uint64_t count);
extern uint64_t pmm_get_free_frames(void);
extern int      vfs_open(const char *path, int flags);
extern int      vfs_close(int fd);
extern int64_t  vfs_read(int fd, void *buf, uint64_t size);
extern int64_t  vfs_write(int fd, const void *buf, uint64_t size);
extern int64_t  vfs_seek(int fd, int64_t offset, int whence);
extern int      vfs_stat(const char *path, void *st);
extern int      vfs_mkdir(const char *path);

struct test_vfs_stat {
    uint32_t type;
    uint64_t size;
    uint64_t blocks;
    uint32_t permissions;
    uint64_t inode;
    uint64_t created;
    uint64_t modified;
    uint64_t accessed;
};

void test_heap_integrity(void)
{
    KTEST_SUITE("Heap Integrity");

    void *p1 = kmalloc(64);
    KTEST_ASSERT_NOT_NULL(p1, "kmalloc(64) returns non-NULL");

    void *p2 = kmalloc(128);
    KTEST_ASSERT_NOT_NULL(p2, "kmalloc(128) returns non-NULL");
    KTEST_ASSERT(p1 != p2, "Two allocs return different pointers");

    memset(p1, 0xAA, 64);
    memset(p2, 0xBB, 128);
    KTEST_ASSERT_EQ(((uint8_t *)p1)[0], 0xAA, "p1 data intact after p2 write");
    KTEST_ASSERT_EQ(((uint8_t *)p2)[0], 0xBB, "p2 data intact");

    kfree(p1);
    kfree(p2);

    void *p3 = kmalloc(0);
    KTEST_ASSERT_NULL(p3, "kmalloc(0) returns NULL");

    void *ptrs[50];
    int alloc_ok = 1;
    for (int i = 0; i < 50; i++) {
        ptrs[i] = kmalloc(32 + i * 8);
        if (!ptrs[i]) { alloc_ok = 0; break; }
    }
    KTEST_ASSERT(alloc_ok, "50 sequential allocs succeed");

    for (int i = 0; i < 50; i++) {
        if (ptrs[i]) kfree(ptrs[i]);
    }

    void *r = kmalloc(32);
    if (r) {
        memset(r, 0x55, 32);
        void *r2 = krealloc(r, 128);
        KTEST_ASSERT_NOT_NULL(r2, "krealloc returns non-NULL");
        if (r2) {
            KTEST_ASSERT_EQ(((uint8_t *)r2)[0], 0x55, "krealloc preserves data");
            KTEST_ASSERT_EQ(((uint8_t *)r2)[31], 0x55, "krealloc preserves last byte");
            kfree(r2);
        }
    }

    KTEST_END();
}

void test_pmm_frames(void)
{
    KTEST_SUITE("PMM Frame Allocation");

    uint64_t free_before = pmm_get_free_frames();
    KTEST_ASSERT_GT(free_before, 0, "Free frames > 0 before test");

    uint64_t f1 = pmm_alloc_frame();
    KTEST_ASSERT_NEQ(f1, 0, "pmm_alloc_frame returns non-zero");
    KTEST_ASSERT_EQ(f1 & 0xFFF, 0, "Frame is page-aligned");

    uint64_t f2 = pmm_alloc_frame();
    KTEST_ASSERT_NEQ(f2, 0, "Second alloc returns non-zero");
    KTEST_ASSERT(f1 != f2, "Two frames are different");

    pmm_free_frame(f1);
    pmm_free_frame(f2);

    uint64_t free_after = pmm_get_free_frames();
    KTEST_ASSERT_EQ(free_before, free_after, "Free count restored after alloc/free");

    uint64_t contig = pmm_alloc_frames(4);
    KTEST_ASSERT_NEQ(contig, 0, "Contiguous 4-frame alloc succeeds");
    KTEST_ASSERT_EQ(contig & 0xFFF, 0, "Contiguous alloc is page-aligned");
    pmm_free_frames(contig, 4);

    free_after = pmm_get_free_frames();
    KTEST_ASSERT_EQ(free_before, free_after, "Free count restored after contiguous alloc/free");

    KTEST_END();
}

void test_vfs_operations(void)
{
    KTEST_SUITE("VFS File Operations");

    int fd = vfs_open("/kt_test.txt", 0x0042);
    KTEST_ASSERT_GE(fd, 0, "Create /kt_test.txt succeeds");

    if (fd >= 0) {
        const char *data = "ktest data 12345";
        int64_t w = vfs_write(fd, data, 16);
        KTEST_ASSERT_EQ(w, 16, "Write 16 bytes succeeds");

        int64_t pos = vfs_seek(fd, 0, 0);
        KTEST_ASSERT_EQ(pos, 0, "Seek to 0 succeeds");

        char buf[32];
        memset(buf, 0, sizeof(buf));
        int64_t r = vfs_read(fd, buf, 32);
        KTEST_ASSERT_EQ(r, 16, "Read returns 16 bytes");
        KTEST_ASSERT_EQ(strcmp(buf, data), 0, "Read data matches written data");

        vfs_close(fd);

        struct test_vfs_stat st;
        memset(&st, 0, sizeof(st));
        int sr = vfs_stat("/kt_test.txt", &st);
        KTEST_ASSERT_EQ(sr, 0, "stat /kt_test.txt succeeds");
        KTEST_ASSERT_EQ(st.type, 1, "stat type is file (1)");
        KTEST_ASSERT_EQ(st.size, 16, "stat size is 16");
    }

    int fd2 = vfs_open("/noexist.txt", 0);
    KTEST_ASSERT_EQ(fd2, -1, "Open non-existent file returns -1");

    KTEST_END();
}

void test_vfs_directories(void)
{
    KTEST_SUITE("VFS Directory Operations");

    int ret = vfs_mkdir("/ktdir");
    KTEST_ASSERT_EQ(ret, 0, "mkdir /ktdir succeeds");

    struct test_vfs_stat st;
    memset(&st, 0, sizeof(st));
    int sr = vfs_stat("/ktdir", &st);
    if (sr == 0) {
        KTEST_ASSERT_EQ(sr, 0, "stat /ktdir succeeds");
        KTEST_ASSERT_EQ(st.type, 2, "stat type is directory (2)");
    } else {
        KTEST_ASSERT_EQ(sr, 0, "stat /ktdir succeeds (FAT32 may not support dir stat)");
    }

    int fd = vfs_open("/ktdir/inner.txt", 0x0042);
    KTEST_ASSERT_GE(fd, 0, "Create file in subdirectory succeeds");
    if (fd >= 0) vfs_close(fd);

    KTEST_END();
}

void test_string_functions(void)
{
    KTEST_SUITE("String Functions");

    KTEST_ASSERT_EQ(strlen("hello"), 5, "strlen(\"hello\") == 5");
    KTEST_ASSERT_EQ(strlen(""), 0, "strlen(\"\") == 0");

    KTEST_ASSERT_EQ(strcmp("abc", "abc"), 0, "strcmp equal strings");
    KTEST_ASSERT(strcmp("abc", "abd") < 0, "strcmp less-than");
    KTEST_ASSERT(strcmp("abd", "abc") > 0, "strcmp greater-than");

    char buf[32];
    memset(buf, 0, sizeof(buf));
    memcpy(buf, "test", 4);
    KTEST_ASSERT_EQ(buf[0], 't', "memcpy byte 0");
    KTEST_ASSERT_EQ(buf[3], 't', "memcpy byte 3");
    KTEST_ASSERT_EQ(buf[4], 0, "memcpy doesn't overwrite");

    memset(buf, 0xFF, 8);
    KTEST_ASSERT_EQ((uint8_t)buf[0], 0xFF, "memset byte 0");
    KTEST_ASSERT_EQ((uint8_t)buf[7], 0xFF, "memset byte 7");
    KTEST_ASSERT_EQ(buf[8], 0, "memset doesn't overwrite");

    KTEST_END();
}

void ktest_regression_run(void)
{
    LOG_INFO("KTEST", "=== Regression Test Suite ===");

    test_heap_integrity();
    test_pmm_frames();
    test_vfs_operations();
    test_vfs_directories();
    test_string_functions();

    LOG_INFO("KTEST", "=== Regression Tests Complete ===");
}
