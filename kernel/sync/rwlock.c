#include <sync.h>
#include <types.h>

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);

extern void     scheduler_block_current(void);
extern void     scheduler_unblock(uint64_t thread_id);
extern uint64_t scheduler_get_current_tid(void);

struct rw_waiter {
    uint64_t          thread_id;
    int               is_writer;
    struct rw_waiter *next;
};

struct rwlock {
    volatile uint32_t  lock;
    int32_t            readers;
    int32_t            writer;
    int32_t            writer_waiting;
    struct rw_waiter  *wait_head;
    struct rw_waiter  *wait_tail;
};

#define MAX_RW_WAITERS 256
static struct rw_waiter rw_pool[MAX_RW_WAITERS];
static volatile uint32_t rw_pool_lock = 0;

static struct rw_waiter *rw_alloc_waiter(void)
{
    spinlock_acquire(&rw_pool_lock);
    for (int i = 0; i < MAX_RW_WAITERS; i++) {
        if (rw_pool[i].thread_id == 0) {
            rw_pool[i].thread_id = (uint64_t)-1;
            rw_pool[i].next = (struct rw_waiter *)0;
            spinlock_release(&rw_pool_lock);
            return &rw_pool[i];
        }
    }
    spinlock_release(&rw_pool_lock);
    return (struct rw_waiter *)0;
}

static void rw_free_waiter(struct rw_waiter *w)
{
    w->thread_id = 0;
    w->next = (struct rw_waiter *)0;
}

void rwlock_init(struct rwlock *rw)
{
    rw->lock = 0;
    rw->readers = 0;
    rw->writer = 0;
    rw->writer_waiting = 0;
    rw->wait_head = (struct rw_waiter *)0;
    rw->wait_tail = (struct rw_waiter *)0;
}

void rwlock_read_lock(struct rwlock *rw)
{
    spinlock_acquire(&rw->lock);

    if (!rw->writer && rw->writer_waiting == 0) {
        rw->readers++;
        spinlock_release(&rw->lock);
        return;
    }

    struct rw_waiter *w = rw_alloc_waiter();
    if (!w) {

        spinlock_release(&rw->lock);
        while (rw->writer || rw->writer_waiting) {
            __asm__ volatile ("pause");
        }
        spinlock_acquire(&rw->lock);
        rw->readers++;
        spinlock_release(&rw->lock);
        return;
    }

    w->thread_id = scheduler_get_current_tid();
    w->is_writer = 0;
    w->next = (struct rw_waiter *)0;

    if (rw->wait_tail) {
        rw->wait_tail->next = w;
    } else {
        rw->wait_head = w;
    }
    rw->wait_tail = w;

    spinlock_release(&rw->lock);
    scheduler_block_current();

}

void rwlock_read_unlock(struct rwlock *rw)
{
    spinlock_acquire(&rw->lock);

    rw->readers--;

    if (rw->readers == 0 && rw->wait_head && rw->wait_head->is_writer) {
        struct rw_waiter *w = rw->wait_head;
        rw->wait_head = w->next;
        if (!rw->wait_head) rw->wait_tail = (struct rw_waiter *)0;

        rw->writer = 1;
        rw->writer_waiting--;

        uint64_t tid = w->thread_id;
        rw_free_waiter(w);

        spinlock_release(&rw->lock);
        scheduler_unblock(tid);
        return;
    }

    spinlock_release(&rw->lock);
}

void rwlock_write_lock(struct rwlock *rw)
{
    spinlock_acquire(&rw->lock);

    if (!rw->writer && rw->readers == 0) {
        rw->writer = 1;
        spinlock_release(&rw->lock);
        return;
    }

    rw->writer_waiting++;

    struct rw_waiter *w = rw_alloc_waiter();
    if (!w) {
        rw->writer_waiting--;
        spinlock_release(&rw->lock);
        while (rw->writer || rw->readers > 0) {
            __asm__ volatile ("pause");
        }
        spinlock_acquire(&rw->lock);
        rw->writer = 1;
        spinlock_release(&rw->lock);
        return;
    }

    w->thread_id = scheduler_get_current_tid();
    w->is_writer = 1;
    w->next = (struct rw_waiter *)0;

    if (rw->wait_tail) {
        rw->wait_tail->next = w;
    } else {
        rw->wait_head = w;
    }
    rw->wait_tail = w;

    spinlock_release(&rw->lock);
    scheduler_block_current();

}

void rwlock_write_unlock(struct rwlock *rw)
{
    spinlock_acquire(&rw->lock);

    rw->writer = 0;

    if (rw->wait_head) {
        if (rw->wait_head->is_writer) {

            struct rw_waiter *w = rw->wait_head;
            rw->wait_head = w->next;
            if (!rw->wait_head) rw->wait_tail = (struct rw_waiter *)0;

            rw->writer = 1;
            rw->writer_waiting--;

            uint64_t tid = w->thread_id;
            rw_free_waiter(w);

            spinlock_release(&rw->lock);
            scheduler_unblock(tid);
            return;
        } else {

            while (rw->wait_head && !rw->wait_head->is_writer) {
                struct rw_waiter *w = rw->wait_head;
                rw->wait_head = w->next;
                if (!rw->wait_head) rw->wait_tail = (struct rw_waiter *)0;

                rw->readers++;

                uint64_t tid = w->thread_id;
                rw_free_waiter(w);
                scheduler_unblock(tid);
            }
        }
    }

    spinlock_release(&rw->lock);
}
