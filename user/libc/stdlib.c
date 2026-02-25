#include <stdlib.h>
#include <string.h>
#include <syscall.h>

void exit(int code)
{
    syscall1(SYS_EXIT, code);
    for (;;);
}

int atoi(const char *s)
{
    int neg = 0, val = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') { s++; }
    while (*s >= '0' && *s <= '9') {
        val = val * 10 + (*s - '0');
        s++;
    }
    return neg ? -val : val;
}

long atol(const char *s)
{
    long neg = 0, val = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') { s++; }
    while (*s >= '0' && *s <= '9') {
        val = val * 10 + (*s - '0');
        s++;
    }
    return neg ? -val : val;
}

static uint64_t heap_start = 0;
static uint64_t heap_end = 0;
static uint64_t heap_cur = 0;

void *malloc(size_t size)
{
    if (size == 0) return NULL;

    size = (size + 15) & ~15ULL;

    if (heap_start == 0) {
        heap_start = (uint64_t)syscall1(SYS_BRK, 0);
        heap_end = heap_start;
        heap_cur = heap_start;
    }

    if (heap_cur + size > heap_end) {
        uint64_t needed = heap_cur + size - heap_end;
        if (needed < 4096) needed = 4096;
        uint64_t new_end = (uint64_t)syscall1(SYS_BRK, (int64_t)(heap_end + needed));
        if (new_end <= heap_end) return NULL;
        heap_end = new_end;
    }

    void *ptr = (void *)heap_cur;
    heap_cur += size;
    return ptr;
}

void free(void *ptr)
{
    (void)ptr;
}

void *realloc(void *ptr, size_t size)
{
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return NULL; }

    void *new_ptr = malloc(size);
    if (new_ptr) {
        memcpy(new_ptr, ptr, size);
    }
    return new_ptr;
}
