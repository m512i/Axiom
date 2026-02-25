#include <mm.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define HEAP_MAGIC      0xDEADBEEFCAFEBABEULL
#define MIN_BLOCK_SIZE  32
#define PAGE_SIZE       4096ULL

struct heap_block {
    uint64_t magic;
    uint64_t size;
    int      is_free;
    struct heap_block *next;
    struct heap_block *prev;
};

#define HEADER_SIZE (sizeof(struct heap_block))

static struct heap_block *heap_start = (struct heap_block *)0;

static uint64_t heap_alloc_count = 0;
static uint64_t heap_free_count = 0;
static uint64_t heap_alloc_bytes = 0;
static uint64_t heap_free_bytes = 0;
static struct heap_block *heap_end   = (struct heap_block *)0;
static uint64_t heap_total_size      = 0;

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t heap_lock = 0;

extern uint64_t vmm_alloc_pages(uint64_t count, uint64_t flags);

static int heap_expand(uint64_t min_size)
{
    uint64_t pages = (min_size + HEADER_SIZE + PAGE_SIZE - 1) / PAGE_SIZE;
    if (pages < 4) pages = 4;

    uint64_t vaddr = vmm_alloc_pages(pages, 0x02 );
    if (vaddr == 0) {
        return -1;
    }

    uint64_t block_size = pages * PAGE_SIZE;

    struct heap_block *new_block = (struct heap_block *)vaddr;
    new_block->magic   = HEAP_MAGIC;
    new_block->size    = block_size - HEADER_SIZE;
    new_block->is_free = 1;
    new_block->next    = (struct heap_block *)0;
    new_block->prev    = heap_end;

    if (heap_end) {
        heap_end->next = new_block;
    }
    heap_end = new_block;

    if (!heap_start) {
        heap_start = new_block;
    }

    heap_total_size += block_size;
    return 0;
}

static void heap_split(struct heap_block *block, uint64_t size)
{
    if (block->size < size + HEADER_SIZE + MIN_BLOCK_SIZE) {
        return;
    }

    struct heap_block *new_block = (struct heap_block *)
        ((uint8_t *)block + HEADER_SIZE + size);

    new_block->magic   = HEAP_MAGIC;
    new_block->size    = block->size - size - HEADER_SIZE;
    new_block->is_free = 1;
    new_block->next    = block->next;
    new_block->prev    = block;

    if (block->next) {
        block->next->prev = new_block;
    } else {
        heap_end = new_block;
    }

    block->next = new_block;
    block->size = size;
}

static void heap_coalesce(struct heap_block *block)
{

    if (block->next && block->next->is_free &&
        block->next->magic == HEAP_MAGIC) {
        block->size += HEADER_SIZE + block->next->size;
        block->next = block->next->next;
        if (block->next) {
            block->next->prev = block;
        } else {
            heap_end = block;
        }
    }

    if (block->prev && block->prev->is_free &&
        block->prev->magic == HEAP_MAGIC) {
        block->prev->size += HEADER_SIZE + block->size;
        block->prev->next = block->next;
        if (block->next) {
            block->next->prev = block->prev;
        } else {
            heap_end = block->prev;
        }
    }
}

void *kmalloc(uint64_t size)
{
    if (size == 0) return (void *)0;

    size = (size + 15) & ~15ULL;

    spinlock_acquire(&heap_lock);

    struct heap_block *block = heap_start;
    while (block) {
        if (block->magic != HEAP_MAGIC) {
            kprintf("HEAP CORRUPTION at %p\n", (void *)block);
            spinlock_release(&heap_lock);
            return (void *)0;
        }

        if (block->is_free && block->size >= size) {
            heap_split(block, size);
            block->is_free = 0;
            heap_alloc_count++;
            heap_alloc_bytes += block->size;
            spinlock_release(&heap_lock);
            return (void *)((uint8_t *)block + HEADER_SIZE);
        }

        block = block->next;
    }

    if (heap_expand(size) != 0) {
        spinlock_release(&heap_lock);
        return (void *)0;
    }

    block = heap_end;
    if (block && block->is_free && block->size >= size) {
        heap_split(block, size);
        block->is_free = 0;
        heap_alloc_count++;
        heap_alloc_bytes += block->size;
        spinlock_release(&heap_lock);
        return (void *)((uint8_t *)block + HEADER_SIZE);
    }

    spinlock_release(&heap_lock);
    return (void *)0;
}

void kfree(void *ptr)
{
    if (!ptr) return;

    spinlock_acquire(&heap_lock);

    struct heap_block *block = (struct heap_block *)
        ((uint8_t *)ptr - HEADER_SIZE);

    if (block->magic != HEAP_MAGIC) {
        kprintf("kfree: Invalid pointer %p (bad magic)\n", ptr);
        spinlock_release(&heap_lock);
        return;
    }

    if (block->is_free) {
        kprintf("kfree: Double free detected at %p\n", ptr);
        spinlock_release(&heap_lock);
        return;
    }

    block->is_free = 1;
    heap_free_count++;
    heap_free_bytes += block->size;
    heap_coalesce(block);

    spinlock_release(&heap_lock);
}

void *krealloc(void *ptr, uint64_t new_size)
{
    if (!ptr) return kmalloc(new_size);
    if (new_size == 0) { kfree(ptr); return (void *)0; }

    struct heap_block *block = (struct heap_block *)
        ((uint8_t *)ptr - HEADER_SIZE);

    if (block->magic != HEAP_MAGIC) return (void *)0;

    if (block->size >= new_size) return ptr;

    void *new_ptr = kmalloc(new_size);
    if (!new_ptr) return (void *)0;

    memcpy(new_ptr, ptr, block->size);
    kfree(ptr);

    return new_ptr;
}

void heap_init(void)
{
    heap_start = (struct heap_block *)0;
    heap_end   = (struct heap_block *)0;
    heap_total_size = 0;

    if (heap_expand(PAGE_SIZE * 16) != 0) {
        kprintf("FATAL: Cannot initialize kernel heap\n");
        return;
    }

    kprintf("Heap: Initialized (%lu bytes)\n", heap_total_size);
}

void heap_stats(void)
{
    spinlock_acquire(&heap_lock);

    uint64_t used_blocks = 0, free_blocks = 0;
    uint64_t used_bytes = 0, free_bytes = 0;
    uint64_t largest_free = 0;

    struct heap_block *block = heap_start;
    while (block) {
        if (block->magic != HEAP_MAGIC) {
            kprintf("HEAP CORRUPTION during stats at %p\n", (void *)block);
            break;
        }
        if (block->is_free) {
            free_blocks++;
            free_bytes += block->size;
            if (block->size > largest_free) largest_free = block->size;
        } else {
            used_blocks++;
            used_bytes += block->size;
        }
        block = block->next;
    }

    spinlock_release(&heap_lock);

    kprintf("=== Heap Statistics ===\n");
    kprintf("  Total size:      %lu bytes\n", heap_total_size);
    kprintf("  Used:            %lu bytes in %lu blocks\n", used_bytes, used_blocks);
    kprintf("  Free:            %lu bytes in %lu blocks\n", free_bytes, free_blocks);
    kprintf("  Largest free:    %lu bytes\n", largest_free);
    kprintf("  Alloc calls:     %lu\n", heap_alloc_count);
    kprintf("  Free calls:      %lu\n", heap_free_count);
    kprintf("  Outstanding:     %lu allocs\n", heap_alloc_count - heap_free_count);
    kprintf("  Alloc'd total:   %lu bytes\n", heap_alloc_bytes);
    kprintf("  Freed total:     %lu bytes\n", heap_free_bytes);
    if (heap_alloc_count > heap_free_count) {
        kprintf("  WARNING: %lu potential leak(s)\n",
                heap_alloc_count - heap_free_count);
    }
}

void heap_dump_blocks(void)
{
    spinlock_acquire(&heap_lock);

    kprintf("=== Allocated Blocks ===\n");
    int count = 0;
    struct heap_block *block = heap_start;
    while (block) {
        if (block->magic != HEAP_MAGIC) break;
        if (!block->is_free) {
            kprintf("  [%d] addr=%p size=%lu\n",
                    count++, (void *)((uint8_t *)block + HEADER_SIZE), block->size);
        }
        block = block->next;
    }
    kprintf("  Total: %d allocated blocks\n", count);

    spinlock_release(&heap_lock);
}
