#include <mm.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define PAGE_SIZE       4096ULL
#define BITS_PER_BYTE   8
#define BITS_PER_QWORD  64

#define MAX_PHYS_MEMORY (4ULL * 1024 * 1024 * 1024)
#define MAX_FRAMES      (MAX_PHYS_MEMORY / PAGE_SIZE)
#define BITMAP_SIZE     (MAX_FRAMES / BITS_PER_BYTE)

#define KERNEL_VMA      0xFFFFFFFF80000000ULL

static uint8_t frame_bitmap[BITMAP_SIZE] __attribute__((aligned(8)));

static uint64_t total_frames    = 0;
static uint64_t used_frames     = 0;
static uint64_t reserved_frames = 0;

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t pmm_lock = 0;

static inline void bitmap_set(uint64_t frame)
{
    frame_bitmap[frame / BITS_PER_BYTE] |= (1 << (frame % BITS_PER_BYTE));
}

static inline void bitmap_clear(uint64_t frame)
{
    frame_bitmap[frame / BITS_PER_BYTE] &= ~(1 << (frame % BITS_PER_BYTE));
}

static inline int bitmap_test(uint64_t frame)
{
    return (frame_bitmap[frame / BITS_PER_BYTE] >> (frame % BITS_PER_BYTE)) & 1;
}

static uint64_t pmm_find_free_frame(void)
{

    uint64_t *bitmap64 = (uint64_t *)frame_bitmap;
    uint64_t qwords = total_frames / BITS_PER_QWORD;

    for (uint64_t i = 0; i < qwords; i++) {
        if (bitmap64[i] != 0xFFFFFFFFFFFFFFFFULL) {

            for (int bit = 0; bit < 64; bit++) {
                uint64_t frame = i * 64 + bit;
                if (frame >= total_frames) break;
                if (!bitmap_test(frame)) {
                    return frame;
                }
            }
        }
    }

    return (uint64_t)-1;
}

static uint64_t pmm_find_free_frames(uint64_t count)
{
    uint64_t consecutive = 0;
    uint64_t start = 0;

    for (uint64_t i = 0; i < total_frames; i++) {
        if (!bitmap_test(i)) {
            if (consecutive == 0) start = i;
            consecutive++;
            if (consecutive == count) return start;
        } else {
            consecutive = 0;
        }
    }

    return (uint64_t)-1;
}

uint64_t pmm_alloc_frame(void)
{
    spinlock_acquire(&pmm_lock);

    uint64_t frame = pmm_find_free_frame();
    if (frame == (uint64_t)-1) {
        spinlock_release(&pmm_lock);
        return 0;
    }

    bitmap_set(frame);
    used_frames++;

    spinlock_release(&pmm_lock);

    return frame * PAGE_SIZE;
}

uint64_t pmm_alloc_frames(uint64_t count)
{
    spinlock_acquire(&pmm_lock);

    uint64_t start = pmm_find_free_frames(count);
    if (start == (uint64_t)-1) {
        spinlock_release(&pmm_lock);
        return 0;
    }

    for (uint64_t i = 0; i < count; i++) {
        bitmap_set(start + i);
    }
    used_frames += count;

    spinlock_release(&pmm_lock);

    return start * PAGE_SIZE;
}

void pmm_free_frame(uint64_t paddr)
{
    uint64_t frame = paddr / PAGE_SIZE;
    if (frame >= total_frames) return;

    spinlock_acquire(&pmm_lock);

    if (bitmap_test(frame)) {
        bitmap_clear(frame);
        used_frames--;
    }

    spinlock_release(&pmm_lock);
}

void pmm_free_frames(uint64_t paddr, uint64_t count)
{
    uint64_t start = paddr / PAGE_SIZE;

    spinlock_acquire(&pmm_lock);

    for (uint64_t i = 0; i < count; i++) {
        uint64_t frame = start + i;
        if (frame < total_frames && bitmap_test(frame)) {
            bitmap_clear(frame);
            used_frames--;
        }
    }

    spinlock_release(&pmm_lock);
}

#define MMAP_TYPE_USABLE    1
#define MMAP_TYPE_RESERVED  2
#define MMAP_TYPE_ACPI_RECL 3
#define MMAP_TYPE_ACPI_NVS  4

void pmm_init(struct mmap_entry *mmap, uint32_t entry_count,
              uint64_t kernel_start, uint64_t kernel_end)
{

    uint64_t max_addr = 0;
    for (uint32_t i = 0; i < entry_count; i++) {
        uint64_t end = mmap[i].base + mmap[i].length;
        if (end > max_addr && mmap[i].type == MMAP_TYPE_USABLE) {
            max_addr = end;
        }
    }

    if (max_addr > MAX_PHYS_MEMORY) {
        max_addr = MAX_PHYS_MEMORY;
    }

    total_frames = max_addr / PAGE_SIZE;

    memset(frame_bitmap, 0xFF, (total_frames + 7) / 8);
    used_frames = total_frames;

    for (uint32_t i = 0; i < entry_count; i++) {
        if (mmap[i].type != MMAP_TYPE_USABLE) continue;

        uint64_t base = (mmap[i].base + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
        uint64_t end  = (mmap[i].base + mmap[i].length) & ~(PAGE_SIZE - 1);

        for (uint64_t addr = base; addr < end; addr += PAGE_SIZE) {
            uint64_t frame = addr / PAGE_SIZE;
            if (frame < total_frames) {
                bitmap_clear(frame);
                used_frames--;
            }
        }
    }

    for (uint64_t frame = 0; frame < (1024 * 1024 / PAGE_SIZE); frame++) {
        if (!bitmap_test(frame)) {
            bitmap_set(frame);
            used_frames++;
            reserved_frames++;
        }
    }

    uint64_t kstart_frame = kernel_start / PAGE_SIZE;
    uint64_t kend_frame   = (kernel_end + PAGE_SIZE - 1) / PAGE_SIZE;
    for (uint64_t frame = kstart_frame; frame < kend_frame; frame++) {
        if (!bitmap_test(frame)) {
            bitmap_set(frame);
            used_frames++;
            reserved_frames++;
        }
    }

    uint64_t bmp_start = ((uint64_t)frame_bitmap - KERNEL_VMA) / PAGE_SIZE;
    uint64_t bmp_end   = bmp_start + (BITMAP_SIZE + PAGE_SIZE - 1) / PAGE_SIZE;
    for (uint64_t frame = bmp_start; frame < bmp_end; frame++) {
        if (frame < total_frames && !bitmap_test(frame)) {
            bitmap_set(frame);
            used_frames++;
            reserved_frames++;
        }
    }

    kprintf("PMM: %lu total frames, %lu used, %lu free (%lu MB available)\n",
            total_frames, used_frames, total_frames - used_frames,
            (total_frames - used_frames) * PAGE_SIZE / (1024 * 1024));
}

uint64_t pmm_get_total_frames(void)  { return total_frames; }
uint64_t pmm_get_used_frames(void)   { return used_frames; }
uint64_t pmm_get_free_frames(void)   { return total_frames - used_frames; }
