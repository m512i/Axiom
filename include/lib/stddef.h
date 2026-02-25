#ifndef _AXIOM_STDDEF_H
#define _AXIOM_STDDEF_H

#include <types.h>

#ifndef NULL
#define NULL    ((void *)0)
#endif

#ifndef offsetof
#define offsetof(type, member)  __builtin_offsetof(type, member)
#endif

#ifndef container_of
#define container_of(ptr, type, member) \
    ((type *)((uint8_t *)(ptr) - offsetof(type, member)))
#endif

#define ALIGN_UP(val, align)    (((val) + (align) - 1) & ~((align) - 1))
#define ALIGN_DOWN(val, align)  ((val) & ~((align) - 1))
#define IS_ALIGNED(val, align)  (((val) & ((align) - 1)) == 0)

#define MIN(a, b)   ((a) < (b) ? (a) : (b))
#define MAX(a, b)   ((a) > (b) ? (a) : (b))
#define CLAMP(x, lo, hi)  (MIN(MAX((x), (lo)), (hi)))

#define ARRAY_SIZE(arr)     (sizeof(arr) / sizeof((arr)[0]))

#define BIT(n)              (1ULL << (n))
#define BIT_SET(val, n)     ((val) |  BIT(n))
#define BIT_CLEAR(val, n)   ((val) & ~BIT(n))
#define BIT_TEST(val, n)    (((val) >> (n)) & 1)
#define BIT_TOGGLE(val, n)  ((val) ^  BIT(n))

#define _STRINGIFY(x)   #x
#define STRINGIFY(x)    _STRINGIFY(x)
#define _CONCAT(a, b)   a##b
#define CONCAT(a, b)    _CONCAT(a, b)

#endif
