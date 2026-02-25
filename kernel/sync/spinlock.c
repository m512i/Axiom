#include <sync.h>
#include <types.h>

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
extern int  spinlock_try(volatile uint32_t *lock);

void spin_lock(spinlock_t *lock)
{
    spinlock_acquire(&lock->locked);
}

void spin_unlock(spinlock_t *lock)
{
    spinlock_release(&lock->locked);
}

int spin_trylock(spinlock_t *lock)
{
    return spinlock_try(&lock->locked);
}

uint64_t spin_lock_irqsave(spinlock_t *lock)
{
    uint64_t flags;
    __asm__ volatile (
        "pushfq\n"
        "pop %0\n"
        "cli"
        : "=r"(flags)
    );

    spinlock_acquire(&lock->locked);
    return flags;
}

void spin_unlock_irqrestore(spinlock_t *lock, uint64_t flags)
{
    spinlock_release(&lock->locked);

    __asm__ volatile (
        "push %0\n"
        "popfq"
        :
        : "r"(flags)
        : "memory", "cc"
    );
}

int spin_is_locked(spinlock_t *lock)
{
    return lock->locked != 0;
}

void spin_init(spinlock_t *lock)
{
    lock->locked = 0;
}
