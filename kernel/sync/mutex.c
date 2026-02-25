#include <sync.h>
#include <types.h>

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);

extern void scheduler_block_current(void);
extern void scheduler_unblock(uint64_t thread_id);
extern uint64_t scheduler_get_current_tid(void);

struct wait_entry {
    uint64_t thread_id;
    struct wait_entry *next;
};

struct mutex {
    volatile uint32_t lock;
    volatile int      held;
    uint64_t          owner;
    struct wait_entry *wait_head;
    struct wait_entry *wait_tail;
};

#define MAX_WAIT_ENTRIES 256
static struct wait_entry wait_pool[MAX_WAIT_ENTRIES];
static volatile uint32_t pool_lock = 0;

static struct wait_entry *alloc_wait_entry(void)
{
    spinlock_acquire(&pool_lock);
    for (int i = 0; i < MAX_WAIT_ENTRIES; i++) {
        if (wait_pool[i].thread_id == 0) {
            wait_pool[i].thread_id = (uint64_t)-1;
            wait_pool[i].next = (struct wait_entry *)0;
            spinlock_release(&pool_lock);
            return &wait_pool[i];
        }
    }
    spinlock_release(&pool_lock);
    return (struct wait_entry *)0;
}

static void free_wait_entry(struct wait_entry *entry)
{
    entry->thread_id = 0;
    entry->next = (struct wait_entry *)0;
}

void mutex_init(struct mutex *m)
{
    m->lock = 0;
    m->held = 0;
    m->owner = 0;
    m->wait_head = (struct wait_entry *)0;
    m->wait_tail = (struct wait_entry *)0;
}

void mutex_lock(struct mutex *m)
{
    spinlock_acquire(&m->lock);

    if (!m->held) {

        m->held = 1;
        m->owner = scheduler_get_current_tid();
        spinlock_release(&m->lock);
        return;
    }

    struct wait_entry *entry = alloc_wait_entry();
    if (!entry) {

        spinlock_release(&m->lock);
        while (m->held) {
            __asm__ volatile ("pause");
        }
        spinlock_acquire(&m->lock);
        m->held = 1;
        m->owner = scheduler_get_current_tid();
        spinlock_release(&m->lock);
        return;
    }

    entry->thread_id = scheduler_get_current_tid();
    entry->next = (struct wait_entry *)0;

    if (m->wait_tail) {
        m->wait_tail->next = entry;
    } else {
        m->wait_head = entry;
    }
    m->wait_tail = entry;

    spinlock_release(&m->lock);

    scheduler_block_current();

}

void mutex_unlock(struct mutex *m)
{
    spinlock_acquire(&m->lock);

    m->held = 0;
    m->owner = 0;

    if (m->wait_head) {
        struct wait_entry *entry = m->wait_head;
        m->wait_head = entry->next;
        if (!m->wait_head) {
            m->wait_tail = (struct wait_entry *)0;
        }

        m->held = 1;
        m->owner = entry->thread_id;

        uint64_t tid = entry->thread_id;
        free_wait_entry(entry);

        spinlock_release(&m->lock);

        scheduler_unblock(tid);
        return;
    }

    spinlock_release(&m->lock);
}

int mutex_trylock(struct mutex *m)
{
    spinlock_acquire(&m->lock);

    if (!m->held) {
        m->held = 1;
        m->owner = scheduler_get_current_tid();
        spinlock_release(&m->lock);
        return 1;
    }

    spinlock_release(&m->lock);
    return 0;
}

int mutex_is_locked(struct mutex *m)
{
    return m->held;
}
