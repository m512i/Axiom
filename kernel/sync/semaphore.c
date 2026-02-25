#include <sync.h>
#include <types.h>

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);

extern void scheduler_block_current(void);
extern void scheduler_unblock(uint64_t thread_id);
extern uint64_t scheduler_get_current_tid(void);

struct sem_waiter {
    uint64_t thread_id;
    struct sem_waiter *next;
};

struct semaphore {
    volatile uint32_t lock;
    int32_t           count;
    struct sem_waiter *wait_head;
    struct sem_waiter *wait_tail;
};

#define MAX_SEM_WAITERS 256
static struct sem_waiter waiter_pool[MAX_SEM_WAITERS];
static volatile uint32_t waiter_pool_lock = 0;

static struct sem_waiter *alloc_waiter(void)
{
    spinlock_acquire(&waiter_pool_lock);
    for (int i = 0; i < MAX_SEM_WAITERS; i++) {
        if (waiter_pool[i].thread_id == 0) {
            waiter_pool[i].thread_id = (uint64_t)-1;
            waiter_pool[i].next = (struct sem_waiter *)0;
            spinlock_release(&waiter_pool_lock);
            return &waiter_pool[i];
        }
    }
    spinlock_release(&waiter_pool_lock);
    return (struct sem_waiter *)0;
}

static void free_waiter(struct sem_waiter *w)
{
    w->thread_id = 0;
    w->next = (struct sem_waiter *)0;
}

void sem_init(struct semaphore *sem, int32_t initial_count)
{
    sem->lock = 0;
    sem->count = initial_count;
    sem->wait_head = (struct sem_waiter *)0;
    sem->wait_tail = (struct sem_waiter *)0;
}

void sem_wait(struct semaphore *sem)
{
    spinlock_acquire(&sem->lock);

    sem->count--;

    if (sem->count >= 0) {

        spinlock_release(&sem->lock);
        return;
    }

    struct sem_waiter *w = alloc_waiter();
    if (!w) {

        sem->count++;
        spinlock_release(&sem->lock);
        while (sem->count <= 0) {
            __asm__ volatile ("pause");
        }
        spinlock_acquire(&sem->lock);
        sem->count--;
        spinlock_release(&sem->lock);
        return;
    }

    w->thread_id = scheduler_get_current_tid();
    w->next = (struct sem_waiter *)0;

    if (sem->wait_tail) {
        sem->wait_tail->next = w;
    } else {
        sem->wait_head = w;
    }
    sem->wait_tail = w;

    spinlock_release(&sem->lock);
    scheduler_block_current();
}

void sem_signal(struct semaphore *sem)
{
    spinlock_acquire(&sem->lock);

    sem->count++;

    if (sem->wait_head) {
        struct sem_waiter *w = sem->wait_head;
        sem->wait_head = w->next;
        if (!sem->wait_head) {
            sem->wait_tail = (struct sem_waiter *)0;
        }

        uint64_t tid = w->thread_id;
        free_waiter(w);

        spinlock_release(&sem->lock);
        scheduler_unblock(tid);
        return;
    }

    spinlock_release(&sem->lock);
}

int sem_trywait(struct semaphore *sem)
{
    spinlock_acquire(&sem->lock);

    if (sem->count > 0) {
        sem->count--;
        spinlock_release(&sem->lock);
        return 1;
    }

    spinlock_release(&sem->lock);
    return 0;
}

int32_t sem_get_count(struct semaphore *sem)
{
    return sem->count;
}
