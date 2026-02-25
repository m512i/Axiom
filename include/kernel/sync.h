#ifndef _AXIOM_SYNC_H
#define _AXIOM_SYNC_H

#include <types.h>

typedef struct {
    volatile uint32_t locked;
} spinlock_t;

#define SPINLOCK_INIT { .locked = 0 }

void     spin_init(spinlock_t *lock);
void     spin_lock(spinlock_t *lock);
void     spin_unlock(spinlock_t *lock);
int      spin_trylock(spinlock_t *lock);
uint64_t spin_lock_irqsave(spinlock_t *lock);
void     spin_unlock_irqrestore(spinlock_t *lock, uint64_t flags);
int      spin_is_locked(spinlock_t *lock);

void spinlock_acquire(volatile uint32_t *lock);
void spinlock_release(volatile uint32_t *lock);
int  spinlock_try(volatile uint32_t *lock);

struct mutex;
void mutex_init(struct mutex *m);
void mutex_lock(struct mutex *m);
void mutex_unlock(struct mutex *m);
int  mutex_trylock(struct mutex *m);
int  mutex_is_locked(struct mutex *m);

struct semaphore;
void    sem_init(struct semaphore *sem, int32_t initial_count);
void    sem_wait(struct semaphore *sem);
void    sem_signal(struct semaphore *sem);
int     sem_trywait(struct semaphore *sem);
int32_t sem_get_count(struct semaphore *sem);

struct wait_queue;
void wq_init(struct wait_queue *wq);
void wq_sleep(struct wait_queue *wq);
int  wq_wake_one(struct wait_queue *wq);
int  wq_wake_all(struct wait_queue *wq);
int  wq_is_empty(struct wait_queue *wq);

struct rwlock;
void rwlock_init(struct rwlock *rw);
void rwlock_read_lock(struct rwlock *rw);
void rwlock_read_unlock(struct rwlock *rw);
void rwlock_write_lock(struct rwlock *rw);
void rwlock_write_unlock(struct rwlock *rw);

#endif
