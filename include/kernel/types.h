#ifndef _AXIOM_TYPES_H
#define _AXIOM_TYPES_H

typedef unsigned char       uint8_t;
typedef unsigned short      uint16_t;
typedef unsigned int        uint32_t;
typedef unsigned long long  uint64_t;

typedef signed char         int8_t;
typedef signed short        int16_t;
typedef signed int          int32_t;
typedef signed long long    int64_t;

typedef uint64_t            size_t;
typedef int64_t             ssize_t;
typedef uint64_t            uintptr_t;
typedef int64_t             intptr_t;
typedef int64_t             ptrdiff_t;

#if !defined(__bool_true_false_are_defined) && !defined(__STDC_VERSION_STDARG_H__) \
    && (__STDC_VERSION__ < 202311L)
typedef int                 bool;
#define true                1
#define false               0
#endif

#define NULL                ((void *)0)

#define UINT8_MAX           0xFF
#define UINT16_MAX          0xFFFF
#define UINT32_MAX          0xFFFFFFFFU
#define UINT64_MAX          0xFFFFFFFFFFFFFFFFULL
#define INT8_MAX            0x7F
#define INT16_MAX           0x7FFF
#define INT32_MAX           0x7FFFFFFF
#define INT64_MAX           0x7FFFFFFFFFFFFFFFLL
#define INT8_MIN            (-128)
#define INT16_MIN           (-32768)
#define INT32_MIN           (-2147483647 - 1)
#define INT64_MIN           (-9223372036854775807LL - 1)

#define PACKED              __attribute__((packed))
#define ALIGNED(n)          __attribute__((aligned(n)))
#define NORETURN            __attribute__((noreturn))
#define UNUSED              __attribute__((unused))
#define LIKELY(x)           __builtin_expect(!!(x), 1)
#define UNLIKELY(x)         __builtin_expect(!!(x), 0)

#define offsetof(type, member) __builtin_offsetof(type, member)
#define container_of(ptr, type, member) \
    ((type *)((uint8_t *)(ptr) - offsetof(type, member)))

#endif
