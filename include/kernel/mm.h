#ifndef _AXIOM_MM_H
#define _AXIOM_MM_H

#include <types.h>

#define PAGE_SIZE           4096ULL
#define PAGE_SHIFT          12
#define PAGE_MASK           (~(PAGE_SIZE - 1))
#define KERNEL_VMA          0xFFFFFFFF80000000ULL

#define PTE_PRESENT         (1ULL << 0)
#define PTE_WRITABLE        (1ULL << 1)
#define PTE_USER            (1ULL << 2)
#define PTE_WRITE_THROUGH   (1ULL << 3)
#define PTE_CACHE_DISABLE   (1ULL << 4)
#define PTE_ACCESSED        (1ULL << 5)
#define PTE_DIRTY           (1ULL << 6)
#define PTE_HUGE            (1ULL << 7)
#define PTE_GLOBAL          (1ULL << 8)
#define PTE_NO_EXECUTE      (1ULL << 63)

struct mmap_entry {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint32_t acpi_attrs;
};

void     pmm_init(struct mmap_entry *mmap, uint32_t entry_count,
                  uint64_t kernel_start, uint64_t kernel_end);
uint64_t pmm_alloc_frame(void);
void     pmm_free_frame(uint64_t paddr);
uint64_t pmm_alloc_frames(uint64_t count);
void     pmm_free_frames(uint64_t paddr, uint64_t count);
uint64_t pmm_get_free_frames(void);
uint64_t pmm_get_total_frames(void);
uint64_t pmm_get_used_frames(void);

struct address_space;
void                 vmm_init(void);
uint64_t             vmm_alloc_pages(uint64_t count, uint64_t flags);
void                 vmm_free_pages(uint64_t vaddr, uint64_t count);
uint64_t             vmm_map_mmio(uint64_t paddr, uint64_t size);
struct address_space *vmm_create_address_space(void);
void                 vmm_switch_address_space(struct address_space *space);

void      paging_init(void);
int       paging_map_page(uint64_t *pml4, uint64_t vaddr, uint64_t paddr, uint64_t flags);
void      paging_unmap_page(uint64_t *pml4, uint64_t vaddr);
uint64_t  paging_virt_to_phys(uint64_t *pml4, uint64_t vaddr);
int       paging_map_range(uint64_t *pml4, uint64_t vaddr, uint64_t paddr,
                           uint64_t size, uint64_t flags);
uint64_t *paging_get_kernel_pml4(void);

void     heap_init(void);
void    *kmalloc(uint64_t size);
void     kfree(void *ptr);
void    *krealloc(void *ptr, uint64_t new_size);

void     buddy_init(uint64_t base, uint64_t size, uint8_t *order_map_storage);
uint64_t buddy_alloc(int order);
void     buddy_free(uint64_t addr, int order);
uint64_t buddy_alloc_pages(uint64_t count);
void     buddy_free_pages(uint64_t addr, uint64_t count);

void     tlb_invalidate_page(uint64_t vaddr);
void     tlb_flush_all(void);

#endif
