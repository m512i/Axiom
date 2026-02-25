#include <kperf.h>
#include <printf.h>
#include <string.h>

static struct kperf_entry entries[KPERF_MAX_ENTRIES];
static int num_entries = 0;

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t perf_lock = 0;

static struct kperf_entry *kperf_find_or_create(const char *label)
{
    for (int i = 0; i < num_entries; i++) {
        if (strcmp(entries[i].label, label) == 0) {
            return &entries[i];
        }
    }
    if (num_entries >= KPERF_MAX_ENTRIES) return (struct kperf_entry *)0;

    struct kperf_entry *e = &entries[num_entries++];
    e->label       = label;
    e->total_ticks = 0;
    e->count       = 0;
    e->min_ticks   = (uint64_t)-1;
    e->max_ticks   = 0;
    return e;
}

void kperf_record(const char *label, uint64_t ticks)
{
    spinlock_acquire(&perf_lock);

    struct kperf_entry *e = kperf_find_or_create(label);
    if (e) {
        e->total_ticks += ticks;
        e->count++;
        if (ticks < e->min_ticks) e->min_ticks = ticks;
        if (ticks > e->max_ticks) e->max_ticks = ticks;
    }

    spinlock_release(&perf_lock);
}

void kperf_report(void)
{
    spinlock_acquire(&perf_lock);

    kprintf("=== Performance Profile ===\n");
    kprintf("  %-24s %8s %12s %12s %12s\n",
            "Label", "Count", "Avg (ticks)", "Min", "Max");

    for (int i = 0; i < num_entries; i++) {
        struct kperf_entry *e = &entries[i];
        uint64_t avg = e->count > 0 ? e->total_ticks / e->count : 0;
        kprintf("  %-24s %8lu %12lu %12lu %12lu\n",
                e->label, e->count, avg, e->min_ticks, e->max_ticks);
    }

    if (num_entries == 0) {
        kprintf("  (no profiling data recorded)\n");
    }

    spinlock_release(&perf_lock);
}

void kperf_reset(void)
{
    spinlock_acquire(&perf_lock);
    num_entries = 0;
    memset(entries, 0, sizeof(entries));
    spinlock_release(&perf_lock);
}
