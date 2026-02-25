#include <sync.h>
#include <types.h>

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);

extern void     scheduler_block_current(void);
extern void     scheduler_unblock(uint64_t thread_id);
extern uint64_t scheduler_get_current_tid(void);

struct wq_node {
    uint64_t       thread_id;
    struct wq_node *next;
};

struct wait_queue {
    volatile uint32_t lock;
    struct wq_node   *head;
    struct wq_node   *tail;
    uint32_t          count;
};

#define MAX_WQ_NODES 512
static struct wq_node wq_pool[MAX_WQ_NODES];
static volatile uint32_t wq_pool_lock = 0;

static struct wq_node *wq_alloc_node(void)
{
    spinlock_acquire(&wq_pool_lock);
    for (int i = 0; i < MAX_WQ_NODES; i++) {
        if (wq_pool[i].thread_id == 0) {
            wq_pool[i].thread_id = (uint64_t)-1;
            wq_pool[i].next = (struct wq_node *)0;
            spinlock_release(&wq_pool_lock);
            return &wq_pool[i];
        }
    }
    spinlock_release(&wq_pool_lock);
    return (struct wq_node *)0;
}

static void wq_free_node(struct wq_node *n)
{
    n->thread_id = 0;
    n->next = (struct wq_node *)0;
}

void wq_init(struct wait_queue *wq)
{
    wq->lock = 0;
    wq->head = (struct wq_node *)0;
    wq->tail = (struct wq_node *)0;
    wq->count = 0;
}

void wq_sleep(struct wait_queue *wq)
{
    struct wq_node *node = wq_alloc_node();
    if (!node) {

        __asm__ volatile ("pause");
        return;
    }

    spinlock_acquire(&wq->lock);

    node->thread_id = scheduler_get_current_tid();
    node->next = (struct wq_node *)0;

    if (wq->tail) {
        wq->tail->next = node;
    } else {
        wq->head = node;
    }
    wq->tail = node;
    wq->count++;

    spinlock_release(&wq->lock);

    scheduler_block_current();
}

int wq_wake_one(struct wait_queue *wq)
{
    spinlock_acquire(&wq->lock);

    if (!wq->head) {
        spinlock_release(&wq->lock);
        return 0;
    }

    struct wq_node *node = wq->head;
    wq->head = node->next;
    if (!wq->head) wq->tail = (struct wq_node *)0;
    wq->count--;

    uint64_t tid = node->thread_id;
    wq_free_node(node);

    spinlock_release(&wq->lock);

    scheduler_unblock(tid);
    return 1;
}

int wq_wake_all(struct wait_queue *wq)
{
    spinlock_acquire(&wq->lock);

    int woken = 0;
    while (wq->head) {
        struct wq_node *node = wq->head;
        wq->head = node->next;

        uint64_t tid = node->thread_id;
        wq_free_node(node);
        woken++;

        scheduler_unblock(tid);
    }
    wq->tail = (struct wq_node *)0;
    wq->count = 0;

    spinlock_release(&wq->lock);
    return woken;
}

int wq_is_empty(struct wait_queue *wq)
{
    return wq->count == 0;
}
