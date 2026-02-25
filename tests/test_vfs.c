#include <vfs.h>
#include <types.h>
#include <printf.h>
#include <string.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST_ASSERT(cond, msg) do { \
    if (cond) { tests_passed++; } \
    else { tests_failed++; kprintf("  FAIL: %s\n", msg); } \
} while (0)

#define MOCK_FILE_SIZE  256

struct mock_file {
    uint8_t  data[MOCK_FILE_SIZE];
    uint64_t offset;
    uint64_t size;
};

static struct mock_file mock_storage;

static int mock_open(void *fs_data, const char *path, int flags, void **file_data)
{
    (void)fs_data;
    (void)flags;

    if (strcmp(path, "/test.txt") == 0 || strcmp(path, "test.txt") == 0) {
        mock_storage.offset = 0;
        *file_data = &mock_storage;
        return 0;
    }
    return -1;
}

static int mock_close(void *file_data)
{
    (void)file_data;
    return 0;
}

static int64_t mock_read(void *file_data, void *buffer, uint64_t size)
{
    struct mock_file *f = (struct mock_file *)file_data;
    if (f->offset >= f->size) return 0;
    if (f->offset + size > f->size) size = f->size - f->offset;
    memcpy(buffer, f->data + f->offset, size);
    f->offset += size;
    return (int64_t)size;
}

static int64_t mock_write(void *file_data, const void *buffer, uint64_t size)
{
    struct mock_file *f = (struct mock_file *)file_data;
    if (f->offset + size > MOCK_FILE_SIZE) size = MOCK_FILE_SIZE - f->offset;
    memcpy(f->data + f->offset, buffer, size);
    f->offset += size;
    if (f->offset > f->size) f->size = f->offset;
    return (int64_t)size;
}

static int64_t mock_seek(void *file_data, int64_t offset, int whence)
{
    struct mock_file *f = (struct mock_file *)file_data;
    int64_t new_offset;
    switch (whence) {
        case VFS_SEEK_SET: new_offset = offset; break;
        case VFS_SEEK_CUR: new_offset = (int64_t)f->offset + offset; break;
        case VFS_SEEK_END: new_offset = (int64_t)f->size + offset; break;
        default: return -1;
    }
    if (new_offset < 0) new_offset = 0;
    f->offset = (uint64_t)new_offset;
    return new_offset;
}

static int mock_sync(void *fs_data)
{
    (void)fs_data;
    return 0;
}

static struct fs_operations mock_ops = {
    .open    = mock_open,
    .close   = mock_close,
    .read    = mock_read,
    .write   = mock_write,
    .seek    = mock_seek,
    .stat    = (void *)0,
    .mkdir   = (void *)0,
    .unlink  = (void *)0,
    .readdir = (void *)0,
    .sync    = mock_sync,
};

static void test_vfs_mount(void)
{
    kprintf("  test_vfs_mount...\n");
    int ret = vfs_mount("/mock", &mock_ops, (void *)0);
    TEST_ASSERT(ret == 0, "Mount should succeed");
}

static void test_vfs_open_close(void)
{
    kprintf("  test_vfs_open_close...\n");

    memset(&mock_storage, 0, sizeof(mock_storage));

    int fd = vfs_open("/mock/test.txt", VFS_O_RDWR);
    TEST_ASSERT(fd >= 0, "Open should succeed");

    int ret = vfs_close(fd);
    TEST_ASSERT(ret == 0, "Close should succeed");

    fd = vfs_open("/mock/nonexistent.txt", VFS_O_RDONLY);
    TEST_ASSERT(fd < 0, "Opening non-existent file should fail");
}

static void test_vfs_read_write(void)
{
    kprintf("  test_vfs_read_write...\n");

    memset(&mock_storage, 0, sizeof(mock_storage));

    int fd = vfs_open("/mock/test.txt", VFS_O_RDWR);
    TEST_ASSERT(fd >= 0, "Open for write should succeed");

    const char *msg = "Hello, Axiom!";
    int64_t written = vfs_write(fd, msg, strlen(msg));
    TEST_ASSERT(written == (int64_t)strlen(msg), "Write should return correct count");

    vfs_seek(fd, 0, VFS_SEEK_SET);

    char buf[64];
    memset(buf, 0, sizeof(buf));
    int64_t read_bytes = vfs_read(fd, buf, 64);
    TEST_ASSERT(read_bytes == (int64_t)strlen(msg), "Read should return correct count");
    TEST_ASSERT(strcmp(buf, msg) == 0, "Read data should match written data");

    vfs_close(fd);
}

static void test_vfs_seek(void)
{
    kprintf("  test_vfs_seek...\n");

    memset(&mock_storage, 0, sizeof(mock_storage));
    mock_storage.size = 100;

    int fd = vfs_open("/mock/test.txt", VFS_O_RDWR);
    TEST_ASSERT(fd >= 0, "Open should succeed");

    int64_t pos = vfs_seek(fd, 50, VFS_SEEK_SET);
    TEST_ASSERT(pos == 50, "SEEK_SET to 50 should return 50");

    pos = vfs_seek(fd, 10, VFS_SEEK_CUR);
    TEST_ASSERT(pos == 60, "SEEK_CUR +10 from 50 should return 60");

    pos = vfs_seek(fd, -10, VFS_SEEK_END);
    TEST_ASSERT(pos == 90, "SEEK_END -10 should return 90");

    vfs_close(fd);
}

static void test_vfs_invalid_fd(void)
{
    kprintf("  test_vfs_invalid_fd...\n");

    TEST_ASSERT(vfs_close(-1) == -1, "Close invalid fd should fail");
    TEST_ASSERT(vfs_close(999) == -1, "Close out-of-range fd should fail");
    TEST_ASSERT(vfs_read(-1, (void *)0, 0) == -1, "Read invalid fd should fail");
    TEST_ASSERT(vfs_write(-1, (void *)0, 0) == -1, "Write invalid fd should fail");
}

void test_vfs_run(void)
{
    kprintf("[TEST] Virtual Filesystem\n");
    tests_passed = 0;
    tests_failed = 0;

    vfs_init();
    test_vfs_mount();
    test_vfs_open_close();
    test_vfs_read_write();
    test_vfs_seek();
    test_vfs_invalid_fd();

    kprintf("[TEST] VFS: %d passed, %d failed\n\n",
            tests_passed, tests_failed);
}
