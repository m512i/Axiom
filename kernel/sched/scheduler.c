#include <sched.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define THREAD_READY        0
#define THREAD_RUNNING      1
#define THREAD_BLOCKED      2
#define THREAD_TERMINATED   3

#define MAX_THREADS         128
#define DEFAULT_QUANTUM     10
#define KERNEL_STACK_SIZE   16384
#define STACK_GUARD_SIZE    4096
#define STACK_CANARY_MAGIC  0xDEADC0DEBEEFCAFEULL

struct thread {
    uint64_t tid;
    uint64_t rsp;
    uint64_t rip;
    uint64_t stack_base;
    uint64_t stack_size;
    uint64_t *stack_canary;
    uint32_t state;
    uint32_t quantum;
    uint32_t priority;
    char     name[32];
};

volatile uint64_t scheduler_ticks = 0;

static struct thread threads[MAX_THREADS];
static uint32_t current_thread = 0;
static uint32_t thread_count = 0;
static uint64_t next_tid = 1;
static volatile uint32_t scheduler_lock = 0;
static int scheduler_enabled = 0;

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
extern uint64_t pmm_alloc_frame(void);
extern uint64_t pmm_alloc_frames(uint64_t count);
extern void pmm_free_frame(uint64_t paddr);
extern void paging_unmap_page(uint64_t *pml4, uint64_t vaddr);
extern uint64_t *paging_get_kernel_pml4(void);
extern void kpanic(const char *fmt, ...) __attribute__((noreturn));

extern void context_switch(uint64_t *old_rsp, uint64_t new_rsp);
extern void thread_entry_trampoline(void);

void scheduler_init(void)
{
    memset(threads, 0, sizeof(threads));
    current_thread = 0;
    thread_count = 0;
    next_tid = 1;
    scheduler_enabled = 0;

    threads[0].tid = next_tid++;
    threads[0].state = THREAD_RUNNING;
    threads[0].quantum = DEFAULT_QUANTUM;
    threads[0].priority = 0;
    strcpy(threads[0].name, "kernel");
    thread_count = 1;

    kprintf("Scheduler: Initialized (max %d threads, quantum=%d ticks)\n",
            MAX_THREADS, DEFAULT_QUANTUM);
}

void scheduler_start(void)
{
    scheduler_enabled = 1;
    kprintf("Scheduler: Started\n");
}

static uint32_t scheduler_find_next(void)
{
    uint32_t next = current_thread;

    for (uint32_t i = 0; i < thread_count; i++) {
        next = (next + 1) % thread_count;
        if (threads[next].state == THREAD_READY) {
            return next;
        }
    }

    return current_thread;
}

static void scheduler_reschedule_locked(void)
{
    uint32_t next = scheduler_find_next();

    if (next != current_thread) {
        struct thread *next_thread = &threads[next];
        next_thread->state = THREAD_RUNNING;

        uint32_t old = current_thread;
        current_thread = next;

        spinlock_release(&scheduler_lock);
        context_switch(&threads[old].rsp, next_thread->rsp);
        return;
    }

    if (threads[current_thread].state == THREAD_READY) {
        threads[current_thread].state = THREAD_RUNNING;
    }

    spinlock_release(&scheduler_lock);
}

void scheduler_tick(void)
{
    scheduler_ticks++;

    if (!scheduler_enabled) return;

    for (uint32_t i = 1; i < thread_count; i++) {
        if (threads[i].state == THREAD_TERMINATED) continue;
        if (threads[i].stack_canary &&
            *threads[i].stack_canary != STACK_CANARY_MAGIC) {
            kpanic("Stack overflow detected in thread '%s' (TID=%lu)",
                   threads[i].name, threads[i].tid);
        }
    }

    if (thread_count <= 1) return;

    spinlock_acquire(&scheduler_lock);

    struct thread *curr = &threads[current_thread];

    if (curr->quantum > 0) {
        curr->quantum--;
    }

    if (curr->quantum == 0) {

        curr->quantum = DEFAULT_QUANTUM;

        if (curr->state == THREAD_RUNNING) {
            curr->state = THREAD_READY;
        }

        uint32_t next = scheduler_find_next();

        if (next != current_thread) {
            struct thread *next_thread = &threads[next];
            next_thread->state = THREAD_RUNNING;

            uint32_t old = current_thread;
            current_thread = next;

            spinlock_release(&scheduler_lock);

            context_switch(&threads[old].rsp, next_thread->rsp);
            return;
        }

        if (curr->state == THREAD_READY) {
            curr->state = THREAD_RUNNING;
        }
    }

    spinlock_release(&scheduler_lock);
}

uint64_t thread_create(void (*entry)(void *), void *arg, const char *name)
{
    spinlock_acquire(&scheduler_lock);

    if (thread_count >= MAX_THREADS) {
        spinlock_release(&scheduler_lock);
        return 0;
    }

    uint32_t idx = thread_count;
    struct thread *t = &threads[idx];

    uint64_t total_size = KERNEL_STACK_SIZE + STACK_GUARD_SIZE;
    uint64_t total_pages = total_size / 4096;
    uint64_t stack_phys = pmm_alloc_frames(total_pages);
    if (stack_phys == 0) {
        spinlock_release(&scheduler_lock);
        return 0;
    }

    uint64_t alloc_base = stack_phys + 0xFFFFFFFF80000000ULL;

    paging_unmap_page(paging_get_kernel_pml4(), alloc_base);

    uint64_t usable_base = alloc_base + STACK_GUARD_SIZE;

    t->tid = next_tid++;
    t->stack_base = alloc_base;
    t->stack_size = total_size;
    t->state = THREAD_READY;
    t->quantum = DEFAULT_QUANTUM;
    t->priority = 1;
    t->rip = (uint64_t)entry;

    t->stack_canary = (uint64_t *)usable_base;
    *t->stack_canary = STACK_CANARY_MAGIC;

    uint64_t stack_top = usable_base + KERNEL_STACK_SIZE;

    uint64_t *sp = (uint64_t *)stack_top;
    *(--sp) = (uint64_t)thread_entry_trampoline;
    *(--sp) = 0;
    *(--sp) = (uint64_t)arg;
    *(--sp) = (uint64_t)entry;
    *(--sp) = 0;
    *(--sp) = 0;
    *(--sp) = 0;

    t->rsp = (uint64_t)sp;

    if (name) {
        strncpy(t->name, name, 31);
        t->name[31] = '\0';
    } else {
        ksprintf(t->name, "thread_%lu", t->tid);
    }

    thread_count++;

    spinlock_release(&scheduler_lock);

    kprintf("Scheduler: Created thread '%s' (TID=%lu)\n", t->name, t->tid);
    return t->tid;
}

void thread_exit(void)
{
    spinlock_acquire(&scheduler_lock);

    threads[current_thread].state = THREAD_TERMINATED;

    scheduler_reschedule_locked();

    for (;;) {
        __asm__ volatile ("hlt");
    }
}

void scheduler_block_current(void)
{
    spinlock_acquire(&scheduler_lock);

    threads[current_thread].state = THREAD_BLOCKED;
    threads[current_thread].quantum = 0;

    scheduler_reschedule_locked();
}

void scheduler_unblock(uint64_t tid)
{
    spinlock_acquire(&scheduler_lock);

    for (uint32_t i = 0; i < thread_count; i++) {
        if (threads[i].tid == tid && threads[i].state == THREAD_BLOCKED) {
            threads[i].state = THREAD_READY;
            break;
        }
    }

    spinlock_release(&scheduler_lock);
}

uint64_t scheduler_get_current_tid(void)
{
    return threads[current_thread].tid;
}

void scheduler_yield(void)
{
    spinlock_acquire(&scheduler_lock);
    threads[current_thread].quantum = 0;

    if (threads[current_thread].state == THREAD_RUNNING) {
        threads[current_thread].state = THREAD_READY;
    }

    scheduler_reschedule_locked();
}
