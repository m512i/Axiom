#ifndef _AXIOM_KTEST_H
#define _AXIOM_KTEST_H

#include <types.h>

struct ktest_suite {
    const char *name;
    int total;
    int passed;
    int failed;
};

void ktest_begin(struct ktest_suite *s, const char *name);
void ktest_assert(struct ktest_suite *s, int condition,
                  const char *file, int line, const char *desc);
int ktest_end(struct ktest_suite *s);

void ktest_run_all(void);

#define KTEST_SUITE(sname) \
    struct ktest_suite _ktest_suite = { .name = (sname), .total = 0, .passed = 0, .failed = 0 }; \
    ktest_begin(&_ktest_suite, (sname))
#define KTEST_END()        ktest_end(&_ktest_suite)

#define KTEST_ASSERT(cond, desc) \
    ktest_assert(&_ktest_suite, (cond), __FILE__, __LINE__, (desc))

#define KTEST_ASSERT_EQ(a, b, desc) \
    ktest_assert(&_ktest_suite, ((a) == (b)), __FILE__, __LINE__, (desc))

#define KTEST_ASSERT_NEQ(a, b, desc) \
    ktest_assert(&_ktest_suite, ((a) != (b)), __FILE__, __LINE__, (desc))

#define KTEST_ASSERT_NULL(ptr, desc) \
    ktest_assert(&_ktest_suite, ((ptr) == (void *)0), __FILE__, __LINE__, (desc))

#define KTEST_ASSERT_NOT_NULL(ptr, desc) \
    ktest_assert(&_ktest_suite, ((ptr) != (void *)0), __FILE__, __LINE__, (desc))

#define KTEST_ASSERT_GE(a, b, desc) \
    ktest_assert(&_ktest_suite, ((a) >= (b)), __FILE__, __LINE__, (desc))

#define KTEST_ASSERT_GT(a, b, desc) \
    ktest_assert(&_ktest_suite, ((a) > (b)), __FILE__, __LINE__, (desc))

typedef void (*ktest_fn)(void);

#define KTEST_MAX_SUITES 32
void ktest_register(const char *name, ktest_fn fn);

#endif
