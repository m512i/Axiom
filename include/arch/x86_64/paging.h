#ifndef _AXIOM_PAGING_H
#define _AXIOM_PAGING_H

#include <types.h>

#define PAGE_SIZE_4K        4096ULL
#define PAGE_SIZE_2M        (2ULL * 1024 * 1024)
#define PAGE_SIZE_1G        (1ULL * 1024 * 1024 * 1024)

#define PTE_PRESENT         (1ULL << 0)
#define PTE_WRITABLE        (1ULL << 1)
#define PTE_USER            (1ULL << 2)
#define PTE_WRITETHROUGH    (1ULL << 3)
#define PTE_NOCACHE         (1ULL << 4)
#define PTE_ACCESSED        (1ULL << 5)
#define PTE_DIRTY           (1ULL << 6)
#define PTE_HUGE            (1ULL << 7)
#define PTE_GLOBAL          (1ULL << 8)
#define PTE_NX              (1ULL << 63)

#define PTE_ADDR_MASK       0x000FFFFFFFFFF000ULL

#define PML4_INDEX(va)      (((va) >> 39) & 0x1FF)
#define PDPT_INDEX(va)      (((va) >> 30) & 0x1FF)
#define PD_INDEX(va)        (((va) >> 21) & 0x1FF)
#define PT_INDEX(va)        (((va) >> 12) & 0x1FF)

#define RECURSIVE_INDEX     510

#define KERNEL_VMA          0xFFFFFFFF80000000ULL

void      paging_init(void);
int       paging_map_page(uint64_t *pml4, uint64_t vaddr, uint64_t paddr, uint64_t flags);
void      paging_unmap_page(uint64_t *pml4, uint64_t vaddr);
uint64_t  paging_virt_to_phys(uint64_t *pml4, uint64_t vaddr);
int       paging_map_range(uint64_t *pml4, uint64_t vaddr, uint64_t paddr,
                           uint64_t size, uint64_t flags);
uint64_t *paging_get_kernel_pml4(void);


void     paging_load_cr3(uint64_t pml4_phys);
uint64_t paging_read_cr3(void);
void     tlb_invalidate_page(uint64_t vaddr);
void     tlb_flush_all(void);

#endif
