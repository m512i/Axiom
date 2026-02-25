#ifndef _AXIOM_KPERF_H
#define _AXIOM_KPERF_H

#include <types.h>

#define KPERF_MAX_ENTRIES 64

struct kperf_entry {
    const char *label;
    uint64_t    start_ticks;
    uint64_t    total_ticks;
    uint64_t    count;
    uint64_t    min_ticks;
    uint64_t    max_ticks;
};

static inline uint64_t kperf_rdtsc(void)
{
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

void kperf_record(const char *label, uint64_t ticks);
void kperf_report(void);
void kperf_reset(void);

#define KPERF_START(label) \
    uint64_t _kperf_start_##label = kperf_rdtsc()

#define KPERF_END(label) \
    do { \
        uint64_t _kperf_end = kperf_rdtsc(); \
        kperf_record(#label, _kperf_end - _kperf_start_##label); \
    } while (0)

#endif
