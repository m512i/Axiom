#ifndef _AXIOM_PANIC_H
#define _AXIOM_PANIC_H

#include <types.h>

void kpanic(const char *fmt, ...) __attribute__((noreturn));
void kpanic_at(const char *file, int line, const char *fmt, ...)
    __attribute__((noreturn));

#ifdef NDEBUG
#define KASSERT(expr)           ((void)0)
#define KASSERT_MSG(expr, msg)  ((void)0)
#else
#define KASSERT(expr) \
    do { \
        if (!(expr)) { \
            kpanic_at(__FILE__, __LINE__, "Assertion failed: %s", #expr); \
        } \
    } while(0)

#define KASSERT_MSG(expr, msg) \
    do { \
        if (!(expr)) { \
            kpanic_at(__FILE__, __LINE__, "Assertion failed: %s (%s)", #expr, msg); \
        } \
    } while(0)
#endif

#endif
