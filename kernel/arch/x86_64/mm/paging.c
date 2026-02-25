#include <paging.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define PTE_PRESENT     (1ULL << 0)
#define PTE_WRITABLE    (1ULL << 1)
#define PTE_USER        (1ULL << 2)
#define PTE_WRITETHROUGH (1ULL << 3)
#define PTE_NOCACHE     (1ULL << 4)
#define PTE_ACCESSED    (1ULL << 5)
#define PTE_DIRTY       (1ULL << 6)
#define PTE_HUGE        (1ULL << 7)
#define PTE_GLOBAL      (1ULL << 8)
#define PTE_NX          (1ULL << 63)

#define PAGE_SIZE       4096ULL
#define PAGE_MASK       (~(PAGE_SIZE - 1))
#define PTE_ADDR_MASK   0x000FFFFFFFFFF000ULL

#define PML4_INDEX(va)  (((va) >> 39) & 0x1FF)
#define PDPT_INDEX(va)  (((va) >> 30) & 0x1FF)
#define PD_INDEX(va)    (((va) >> 21) & 0x1FF)
#define PT_INDEX(va)    (((va) >> 12) & 0x1FF)

#define RECURSIVE_INDEX 510

#define KERNEL_VMA      0xFFFFFFFF80000000ULL

extern uint64_t pmm_alloc_frame(void);
extern void pmm_free_frame(uint64_t frame);

extern void paging_load_cr3(uint64_t pml4_phys);
extern uint64_t paging_read_cr3(void);
extern void tlb_invalidate_page(uint64_t vaddr);
extern void tlb_flush_all(void);

static uint64_t *kernel_pml4 = (uint64_t *)0;

static uint64_t *paging_alloc_table(void)
{
    uint64_t frame = pmm_alloc_frame();
    if (frame == 0) {
        return (uint64_t *)0;
    }

    uint64_t *table = (uint64_t *)frame;
    memset(table, 0, PAGE_SIZE);
    return table;
}

static uint64_t *paging_get_or_create(uint64_t *table, uint64_t index, uint64_t flags)
{
    if (table[index] & PTE_PRESENT) {

        if (table[index] & PTE_HUGE) {
            uint64_t huge_phys = table[index] & 0x000FFFFFFFE00000ULL;
            uint64_t old_flags = table[index] & 0xFFF;
            old_flags &= ~PTE_HUGE;

            uint64_t *new_table = paging_alloc_table();
            if (!new_table) return (uint64_t *)0;

            for (int i = 0; i < 512; i++) {
                new_table[i] = (huge_phys + i * PAGE_SIZE) | old_flags | PTE_PRESENT;
            }

            table[index] = (uint64_t)new_table | PTE_PRESENT | PTE_WRITABLE;
            if (flags & PTE_USER) table[index] |= PTE_USER;
        }

        if (flags & PTE_USER) table[index] |= PTE_USER;
        return (uint64_t *)(table[index] & PTE_ADDR_MASK);
    }

    uint64_t *new_table = paging_alloc_table();
    if (!new_table) {
        return (uint64_t *)0;
    }
    uint64_t phys = (uint64_t)new_table;
    table[index] = phys | flags | PTE_PRESENT | PTE_WRITABLE;
    return (uint64_t *)(table[index] & PTE_ADDR_MASK);
}

int paging_map_page(uint64_t *pml4, uint64_t vaddr, uint64_t paddr, uint64_t flags)
{
    uint64_t *pdpt = paging_get_or_create(pml4, PML4_INDEX(vaddr), flags);
    if (!pdpt) {
        kprintf("paging: PDPT alloc failed for vaddr=%016lx pml4=%p idx=%lu entry=%016lx\n",
                vaddr, pml4, PML4_INDEX(vaddr), pml4[PML4_INDEX(vaddr)]);
        return -1;
    }

    uint64_t *pd = paging_get_or_create(pdpt, PDPT_INDEX(vaddr), flags);
    if (!pd) {
        kprintf("paging: PD alloc failed for vaddr=%016lx pdpt=%p idx=%lu entry=%016lx\n",
                vaddr, pdpt, PDPT_INDEX(vaddr), pdpt[PDPT_INDEX(vaddr)]);
        return -1;
    }

    uint64_t *pt = paging_get_or_create(pd, PD_INDEX(vaddr), flags);
    if (!pt) {
        kprintf("paging: PT alloc failed for vaddr=%016lx pd=%p idx=%lu entry=%016lx\n",
                vaddr, pd, PD_INDEX(vaddr), pd[PD_INDEX(vaddr)]);
        return -1;
    }

    pt[PT_INDEX(vaddr)] = (paddr & PTE_ADDR_MASK) | flags | PTE_PRESENT;

    tlb_invalidate_page(vaddr);
    return 0;
}

void paging_unmap_page(uint64_t *pml4, uint64_t vaddr)
{
    uint64_t pml4e = pml4[PML4_INDEX(vaddr)];
    if (!(pml4e & PTE_PRESENT)) return;

    uint64_t *pdpt = (uint64_t *)(pml4e & PTE_ADDR_MASK);
    uint64_t pdpte = pdpt[PDPT_INDEX(vaddr)];
    if (!(pdpte & PTE_PRESENT)) return;

    uint64_t *pd = (uint64_t *)(pdpte & PTE_ADDR_MASK);
    uint64_t pde = pd[PD_INDEX(vaddr)];
    if (!(pde & PTE_PRESENT)) return;

    uint64_t *pt = (uint64_t *)(pde & PTE_ADDR_MASK);
    pt[PT_INDEX(vaddr)] = 0;

    tlb_invalidate_page(vaddr);
}

uint64_t paging_virt_to_phys(uint64_t *pml4, uint64_t vaddr)
{
    uint64_t pml4e = pml4[PML4_INDEX(vaddr)];
    if (!(pml4e & PTE_PRESENT)) return 0;

    uint64_t *pdpt = (uint64_t *)(pml4e & PTE_ADDR_MASK);
    uint64_t pdpte = pdpt[PDPT_INDEX(vaddr)];
    if (!(pdpte & PTE_PRESENT)) return 0;

    if (pdpte & PTE_HUGE) {              
        return (pdpte & 0x000FFFFFC0000000ULL) | (vaddr & 0x3FFFFFFF);
    }

    uint64_t *pd = (uint64_t *)(pdpte & PTE_ADDR_MASK);
    uint64_t pde = pd[PD_INDEX(vaddr)];
    if (!(pde & PTE_PRESENT)) return 0;

    if (pde & PTE_HUGE) {                
        return (pde & 0x000FFFFFFFE00000ULL) | (vaddr & 0x1FFFFF);
    }

    uint64_t *pt = (uint64_t *)(pde & PTE_ADDR_MASK);
    uint64_t pte = pt[PT_INDEX(vaddr)];
    if (!(pte & PTE_PRESENT)) return 0;

    return (pte & PTE_ADDR_MASK) | (vaddr & 0xFFF);
}

int paging_map_range(uint64_t *pml4, uint64_t vaddr, uint64_t paddr,
                     uint64_t size, uint64_t flags)
{
    uint64_t pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    for (uint64_t i = 0; i < pages; i++) {
        if (paging_map_page(pml4, vaddr + i * PAGE_SIZE,
                            paddr + i * PAGE_SIZE, flags) != 0) {
            return -1;
        }
    }
    return 0;
}

void paging_init(void)
{

    uint64_t cr3 = paging_read_cr3();
    kernel_pml4 = (uint64_t *)cr3;

    kprintf("Paging: Using boot page tables (CR3=0x%lx)\n", cr3);
}

uint64_t *paging_get_kernel_pml4(void)
{
    return kernel_pml4;
}
