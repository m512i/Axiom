#include <vm.h>
#include <mm.h>
#include <paging.h>
#include <process.h>
#include <types.h>
#include <printf.h>
#include <string.h>
#include <log.h>

#define KERNEL_VMA      0xFFFFFFFF80000000ULL
#define PAGE_SIZE       4096ULL

#define PF_PRESENT      (1ULL << 0)
#define PF_WRITE        (1ULL << 1)
#define PF_USER         (1ULL << 2)

#define PF_ERR_PRESENT  (1ULL << 0)
#define PF_ERR_WRITE    (1ULL << 1)
#define PF_ERR_USER     (1ULL << 2)

extern uint64_t pmm_alloc_frame(void);
extern void     pmm_free_frame(uint64_t paddr);
extern int      paging_map_page(uint64_t *pml4, uint64_t vaddr,
                                uint64_t paddr, uint64_t flags);
extern void     paging_unmap_page(uint64_t *pml4, uint64_t vaddr);
extern uint64_t paging_virt_to_phys(uint64_t *pml4, uint64_t vaddr);
extern void     tlb_invalidate_page(uint64_t vaddr);

extern int64_t  vfs_read(int fd, void *buffer, uint64_t size);
extern int64_t  vfs_seek(int fd, int64_t offset, int whence);

struct address_space {
    uint64_t   *pml4;
    void       *regions;
    uint64_t    total_mapped;
    struct vma  vmas[MAX_VMAS];
};

static uint8_t  swap_bitmap[SWAP_MAX_SLOTS / 8];
static uint64_t swap_store_base = 0;
static int      swap_enabled = 0;

void swap_init(void)
{

    memset(swap_bitmap, 0, sizeof(swap_bitmap));

    uint64_t swap_pages = SWAP_MAX_SLOTS;
    uint64_t base = 0;

    base = buddy_alloc(10);
    if (base) {
        swap_store_base = base;
        swap_enabled = 1;
        LOG_OK("SWAP", "Initialized %lu KB RAM-backed swap at %016lx",
               (swap_pages * PAGE_SIZE) / 1024, base);
    } else {
        swap_enabled = 0;
        LOG_INFO("SWAP", "No swap space available (buddy not initialized)");
    }
}

static int swap_alloc_slot(void)
{
    if (!swap_enabled) return -1;
    for (int i = 0; i < SWAP_MAX_SLOTS; i++) {
        int byte = i / 8;
        int bit = i % 8;
        if (!(swap_bitmap[byte] & (1 << bit))) {
            swap_bitmap[byte] |= (1 << bit);
            return i;
        }
    }
    return -1;
}

static void swap_free_slot(int slot)
{
    if (slot < 0 || slot >= SWAP_MAX_SLOTS) return;
    int byte = slot / 8;
    int bit = slot % 8;
    swap_bitmap[byte] &= ~(1 << bit);
}

int swap_out_page(uint64_t *pml4, uint64_t vaddr)
{
    if (!swap_enabled) return -1;

    uint64_t paddr = paging_virt_to_phys(pml4, vaddr);
    if (paddr == 0) return -1;

    int slot = swap_alloc_slot();
    if (slot < 0) return -1;

    uint64_t swap_addr = swap_store_base + (uint64_t)slot * PAGE_SIZE;
    memcpy((void *)swap_addr, (void *)paddr, PAGE_SIZE);

    paging_unmap_page(pml4, vaddr);

    pmm_free_frame(paddr);

    return slot;
}

int swap_in_page(uint64_t *pml4, uint64_t vaddr, uint64_t *out_frame)
{
    (void)pml4; (void)vaddr;
    if (!swap_enabled) return -1;

    uint64_t frame = pmm_alloc_frame();
    if (frame == 0) return -1;

    memset((void *)frame, 0, PAGE_SIZE);

    if (out_frame) *out_frame = frame;
    return 0;
}

struct vma *vma_find(struct address_space *as, uint64_t addr)
{
    if (!as) return (void *)0;
    for (int i = 0; i < MAX_VMAS; i++) {
        struct vma *v = &as->vmas[i];
        if (v->active && addr >= v->base && addr < v->base + v->size) {
            return v;
        }
    }
    return (void *)0;
}

struct vma *vma_create(struct address_space *as, uint64_t base, uint64_t size,
                       uint32_t flags, uint32_t type)
{
    if (!as) return (void *)0;

    base &= ~(PAGE_SIZE - 1);
    size = (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    for (int i = 0; i < MAX_VMAS; i++) {
        struct vma *v = &as->vmas[i];
        if (!v->active) {
            v->base = base;
            v->size = size;
            v->flags = flags;
            v->type = type;
            v->fd = -1;
            v->file_offset = 0;
            v->active = 1;
            return v;
        }
    }
    return (void *)0;
}

void vma_destroy(struct address_space *as, struct vma *v)
{
    if (!as || !v) return;

    for (uint64_t addr = v->base; addr < v->base + v->size; addr += PAGE_SIZE) {
        uint64_t paddr = paging_virt_to_phys(as->pml4, addr);
        if (paddr != 0) {
            paging_unmap_page(as->pml4, addr);
            pmm_free_frame(paddr);
        }
    }

    v->active = 0;
}

int vm_handle_page_fault(uint64_t fault_addr, uint64_t error_code,
                         struct address_space *as)
{
    if (!as) return -1;

    struct vma *v = vma_find(as, fault_addr);
    if (!v) return -1;

    if ((error_code & PF_ERR_WRITE) && !(v->flags & VMA_WRITE)) {
        return -1;
    }

    uint64_t frame = pmm_alloc_frame();
    if (frame == 0) return -1;

    memset((void *)frame, 0, PAGE_SIZE);

    if (v->type == VMA_FILE && v->fd >= 0) {
        uint64_t page_base = fault_addr & ~(PAGE_SIZE - 1);
        uint64_t offset_in_vma = page_base - v->base;
        uint64_t file_off = v->file_offset + offset_in_vma;

        vfs_seek(v->fd, (int64_t)file_off, 0 );
        vfs_read(v->fd, (void *)frame, PAGE_SIZE);
    }

    uint64_t pte_flags = PF_PRESENT;
    if (v->flags & VMA_WRITE) pte_flags |= PF_WRITE;
    if (v->flags & VMA_USER)  pte_flags |= PF_USER;

    uint64_t page_addr = fault_addr & ~(PAGE_SIZE - 1);
    paging_map_page(as->pml4, page_addr, frame, pte_flags);

    return 0;
}

uint64_t vm_brk(struct process *p, uint64_t new_brk)
{
    if (!p || !p->addr_space) return 0;

    struct address_space *as = (struct address_space *)p->addr_space;
    uint64_t old_brk = p->brk;

    if (new_brk == 0) return old_brk;

    uint64_t old_page = (old_brk + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    uint64_t new_page = (new_brk + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    if (new_brk > old_brk) {

        struct vma *heap_vma = (void *)0;
        for (int i = 0; i < MAX_VMAS; i++) {
            if (as->vmas[i].active && as->vmas[i].type == VMA_HEAP) {
                heap_vma = &as->vmas[i];
                break;
            }
        }

        if (!heap_vma) {

            heap_vma = vma_create(as, old_page, new_page - old_page,
                                  VMA_READ | VMA_WRITE | VMA_USER, VMA_HEAP);
            if (!heap_vma) return old_brk;
        } else {

            heap_vma->size = new_page - heap_vma->base;
        }

    } else if (new_brk < old_brk) {

        for (uint64_t addr = new_page; addr < old_page; addr += PAGE_SIZE) {
            uint64_t paddr = paging_virt_to_phys(as->pml4, addr);
            if (paddr != 0) {
                paging_unmap_page(as->pml4, addr);
                pmm_free_frame(paddr);
            }
        }

        for (int i = 0; i < MAX_VMAS; i++) {
            if (as->vmas[i].active && as->vmas[i].type == VMA_HEAP) {
                if (new_page <= as->vmas[i].base) {
                    as->vmas[i].active = 0;
                } else {
                    as->vmas[i].size = new_page - as->vmas[i].base;
                }
                break;
            }
        }
    }

    p->brk = new_brk;
    return new_brk;
}

static uint64_t mmap_hint = 0x0000000010000000ULL;

uint64_t vm_mmap(struct process *p, uint64_t addr, uint64_t length,
                 uint32_t prot, int fd, uint64_t offset)
{
    if (!p || !p->addr_space) return (uint64_t)-1;

    struct address_space *as = (struct address_space *)p->addr_space;

    length = (length + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    if (length == 0) return (uint64_t)-1;

    if (addr == 0) {
        addr = mmap_hint;
        mmap_hint += length;

        mmap_hint = (mmap_hint + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    } else {
        addr &= ~(PAGE_SIZE - 1);
    }

    uint32_t type = (fd >= 0) ? VMA_FILE : VMA_ANON;
    uint32_t flags = VMA_USER;
    if (prot & VMA_READ)  flags |= VMA_READ;
    if (prot & VMA_WRITE) flags |= VMA_WRITE;
    if (prot & VMA_EXEC)  flags |= VMA_EXEC;

    struct vma *v = vma_create(as, addr, length, flags, type);
    if (!v) return (uint64_t)-1;

    if (type == VMA_FILE) {
        v->fd = fd;
        v->file_offset = offset;
    }

    return addr;
}

int vm_munmap(struct process *p, uint64_t addr, uint64_t length)
{
    if (!p || !p->addr_space) return -1;

    struct address_space *as = (struct address_space *)p->addr_space;

    addr &= ~(PAGE_SIZE - 1);
    length = (length + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    struct vma *v = vma_find(as, addr);
    if (!v) return -1;

    if (addr == v->base && length >= v->size) {
        vma_destroy(as, v);
        return 0;
    }

    for (uint64_t a = addr; a < addr + length; a += PAGE_SIZE) {
        uint64_t paddr = paging_virt_to_phys(as->pml4, a);
        if (paddr != 0) {
            paging_unmap_page(as->pml4, a);
            pmm_free_frame(paddr);
        }
    }

    return 0;
}

static int buddy_initialized = 0;

void vm_buddy_init(void)
{

    extern uint64_t pmm_get_free_frames(void);
    uint64_t free_frames = pmm_get_free_frames();

    uint64_t buddy_pages = free_frames / 4;
    if (buddy_pages > 16384) buddy_pages = 16384;
    if (buddy_pages < 256) {
        LOG_INFO("BUDDY", "Not enough memory for buddy allocator");
        return;
    }

    extern uint64_t pmm_alloc_frames(uint64_t count);
    uint64_t base = pmm_alloc_frames(buddy_pages);
    if (base == 0) {
        LOG_INFO("BUDDY", "Failed to allocate buddy region");
        return;
    }

    uint64_t map_pages = (buddy_pages + PAGE_SIZE - 1) / PAGE_SIZE;
    uint64_t map_phys = pmm_alloc_frames(map_pages);
    if (map_phys == 0) {
        extern void pmm_free_frames(uint64_t, uint64_t);
        pmm_free_frames(base, buddy_pages);
        return;
    }

    buddy_init(base, buddy_pages * PAGE_SIZE, (uint8_t *)map_phys);
    buddy_initialized = 1;

    LOG_OK("BUDDY", "Initialized with %lu pages (%lu MB) at %016lx",
           buddy_pages, (buddy_pages * PAGE_SIZE) / (1024 * 1024), base);
}

uint64_t vm_alloc_pages(uint64_t count)
{
    if (count == 1) return pmm_alloc_frame();
    if (buddy_initialized) return buddy_alloc_pages(count);

    extern uint64_t pmm_alloc_frames(uint64_t count);
    return pmm_alloc_frames(count);
}

void vm_free_pages(uint64_t addr, uint64_t count)
{
    if (count == 1) { pmm_free_frame(addr); return; }
    if (buddy_initialized) { buddy_free_pages(addr, count); return; }

    extern void pmm_free_frames(uint64_t, uint64_t);
    pmm_free_frames(addr, count);
}
