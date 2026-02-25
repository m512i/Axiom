#include <string.h>
#include <types.h>
#include <printf.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST_ASSERT(cond, msg) do { \
    if (cond) { tests_passed++; } \
    else { tests_failed++; kprintf("  FAIL: %s\n", msg); } \
} while (0)

static void test_memcpy(void)
{
    kprintf("  test_memcpy...\n");
    uint8_t src[64], dst[64];
    for (int i = 0; i < 64; i++) src[i] = (uint8_t)i;
    memset(dst, 0, 64);

    memcpy(dst, src, 64);
    TEST_ASSERT(memcmp(src, dst, 64) == 0, "memcpy should copy all bytes");

    memset(dst, 0, 64);
    memcpy(dst, src, 0);
    TEST_ASSERT(dst[0] == 0, "memcpy with n=0 should not copy");
}

static void test_memset(void)
{
    kprintf("  test_memset...\n");
    uint8_t buf[64];
    memset(buf, 0xAB, 64);
    int ok = 1;
    for (int i = 0; i < 64; i++) { if (buf[i] != 0xAB) ok = 0; }
    TEST_ASSERT(ok, "memset should fill all bytes");

    memset(buf, 0, 64);
    ok = 1;
    for (int i = 0; i < 64; i++) { if (buf[i] != 0) ok = 0; }
    TEST_ASSERT(ok, "memset with 0 should zero all bytes");
}

static void test_memmove(void)
{
    kprintf("  test_memmove...\n");
    uint8_t buf[64];
    for (int i = 0; i < 64; i++) buf[i] = (uint8_t)i;

    memmove(buf + 4, buf, 32);
    TEST_ASSERT(buf[4] == 0 && buf[5] == 1 && buf[35] == 31,
                "memmove forward overlap should work");

    for (int i = 0; i < 64; i++) buf[i] = (uint8_t)i;

    memmove(buf, buf + 4, 32);
    TEST_ASSERT(buf[0] == 4 && buf[1] == 5 && buf[31] == 35,
                "memmove backward overlap should work");
}

static void test_strcmp(void)
{
    kprintf("  test_strcmp...\n");
    TEST_ASSERT(strcmp("hello", "hello") == 0, "Equal strings");
    TEST_ASSERT(strcmp("abc", "abd") < 0, "abc < abd");
    TEST_ASSERT(strcmp("abd", "abc") > 0, "abd > abc");
    TEST_ASSERT(strcmp("", "") == 0, "Empty strings equal");
    TEST_ASSERT(strcmp("a", "") > 0, "Non-empty > empty");
}

static void test_strlen(void)
{
    kprintf("  test_strlen...\n");
    TEST_ASSERT(strlen("") == 0, "Empty string length = 0");
    TEST_ASSERT(strlen("hello") == 5, "hello length = 5");
    TEST_ASSERT(strlen("a") == 1, "Single char length = 1");
}

static void test_strcpy(void)
{
    kprintf("  test_strcpy...\n");
    char buf[32];
    strcpy(buf, "hello");
    TEST_ASSERT(strcmp(buf, "hello") == 0, "strcpy should copy string");
    TEST_ASSERT(buf[5] == '\0', "strcpy should null-terminate");
}

static void test_strchr(void)
{
    kprintf("  test_strchr...\n");
    const char *s = "hello world";
    TEST_ASSERT(strchr(s, 'w') == s + 6, "strchr should find 'w'");
    TEST_ASSERT(strchr(s, 'z') == NULL, "strchr should return NULL for missing");
    TEST_ASSERT(strchr(s, '\0') == s + 11, "strchr should find null terminator");
}

void test_string_run(void)
{
    kprintf("[TEST] String/Memory Functions\n");
    tests_passed = 0;
    tests_failed = 0;

    test_memcpy();
    test_memset();
    test_memmove();
    test_strcmp();
    test_strlen();
    test_strcpy();
    test_strchr();

    kprintf("[TEST] String: %d passed, %d failed\n\n",
            tests_passed, tests_failed);
}
