#include <mm.h>
#include <paging.h>
#include <vm.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define KERNEL_VMA          0xFFFFFFFF80000000ULL
#define KERNEL_HEAP_START   0xFFFF800000000000ULL
#define KERNEL_HEAP_END     0xFFFF800040000000ULL
#define MMIO_REGION_START   0xFFFF800040000000ULL
#define MMIO_REGION_END     0xFFFF800080000000ULL
#define USER_SPACE_START    0x0000000000400000ULL
#define USER_SPACE_END      0x00007FFFFFFFF000ULL

#define PAGE_SIZE           4096ULL

#define VMM_READ            (1ULL << 0)
#define VMM_WRITE           (1ULL << 1)
#define VMM_USER            (1ULL << 2)
#define VMM_EXEC            (0ULL)
#define VMM_NOEXEC          (1ULL << 63)

struct vm_region {
    uint64_t base;
    uint64_t size;
    uint64_t flags;
    struct vm_region *next;
};

struct address_space {
    uint64_t *pml4;
    struct vm_region *regions;
    uint64_t total_mapped;
    struct vma vmas[MAX_VMAS];
};

static struct address_space kernel_space;

static uint64_t kernel_heap_current = KERNEL_HEAP_START;

static uint64_t mmio_current = MMIO_REGION_START;

extern uint64_t pmm_alloc_frame(void);
extern void pmm_free_frame(uint64_t paddr);
extern int paging_map_page(uint64_t *pml4, uint64_t vaddr,
                           uint64_t paddr, uint64_t flags);
extern void paging_unmap_page(uint64_t *pml4, uint64_t vaddr);
extern uint64_t *paging_get_kernel_pml4(void);

void vmm_init(void)
{
    kernel_space.pml4 = paging_get_kernel_pml4();
    kernel_space.regions = (struct vm_region *)0;
    kernel_space.total_mapped = 0;

    kernel_heap_current = KERNEL_HEAP_START;
    mmio_current = MMIO_REGION_START;

    kprintf("VMM: Initialized (heap at %016lx)\n", KERNEL_HEAP_START);
}

uint64_t vmm_alloc_pages(uint64_t count, uint64_t flags)
{
    uint64_t size = count * PAGE_SIZE;

    if (kernel_heap_current + size > KERNEL_HEAP_END) {
        kprintf("VMM: Kernel heap exhausted\n");
        return 0;
    }

    uint64_t vaddr = kernel_heap_current;

    for (uint64_t i = 0; i < count; i++) {
        uint64_t paddr = pmm_alloc_frame();
        if (paddr == 0) {

            for (uint64_t j = 0; j < i; j++) {
                uint64_t va = vaddr + j * PAGE_SIZE;
                uint64_t pa = paging_virt_to_phys(kernel_space.pml4, va);
                paging_unmap_page(kernel_space.pml4, va);
                if (pa != 0) pmm_free_frame(pa);
            }
            return 0;
        }

        uint64_t pte_flags = (1ULL << 0);
        if (flags & VMM_WRITE) pte_flags |= (1ULL << 1);
        if (flags & VMM_USER)  pte_flags |= (1ULL << 2);

        paging_map_page(kernel_space.pml4,
                        vaddr + i * PAGE_SIZE, paddr, pte_flags);
    }

    kernel_heap_current += size;
    kernel_space.total_mapped += size;

    return vaddr;
}

void vmm_free_pages(uint64_t vaddr, uint64_t count)
{
    for (uint64_t i = 0; i < count; i++) {
        uint64_t va = vaddr + i * PAGE_SIZE;
        uint64_t paddr = paging_virt_to_phys(kernel_space.pml4, va);
        if (paddr != 0) {
            paging_unmap_page(kernel_space.pml4, va);
            pmm_free_frame(paddr);
        }
    }
}

uint64_t vmm_map_mmio(uint64_t paddr, uint64_t size)
{

    size = (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    if (mmio_current + size > MMIO_REGION_END) {
        kprintf("VMM: MMIO region exhausted\n");
        return 0;
    }

    uint64_t vaddr = mmio_current;
    uint64_t pages = size / PAGE_SIZE;

    for (uint64_t i = 0; i < pages; i++) {

        uint64_t flags = (1ULL << 0) | (1ULL << 1) | (1ULL << 4);
        paging_map_page(kernel_space.pml4,
                        vaddr + i * PAGE_SIZE,
                        paddr + i * PAGE_SIZE, flags);
    }

    mmio_current += size;

    return vaddr;
}

struct address_space *vmm_create_address_space(void)
{

    struct address_space *space = (struct address_space *)
        vmm_alloc_pages(1, VMM_WRITE);
    if (!space) return (struct address_space *)0;

    uint64_t pml4_phys = pmm_alloc_frame();
    if (pml4_phys == 0) return (struct address_space *)0;

    space->pml4 = (uint64_t *)pml4_phys;
    space->regions = (struct vm_region *)0;
    space->total_mapped = 0;
    memset(space->vmas, 0, sizeof(space->vmas));

    uint64_t *kpml4 = paging_get_kernel_pml4();

    for (int i = 1; i < 256; i++) {
        space->pml4[i] = 0;
    }
    for (int i = 256; i < 512; i++) {
        space->pml4[i] = kpml4[i];
    }

    if (kpml4[0] & (1ULL << 0)) {
        uint64_t *old_pdpt = (uint64_t *)(kpml4[0] & 0x000FFFFFFFFFF000ULL);
        uint64_t new_pdpt_phys = pmm_alloc_frame();
        if (new_pdpt_phys == 0) return (struct address_space *)0;
        uint64_t *new_pdpt = (uint64_t *)new_pdpt_phys;

        for (int i = 0; i < 512; i++) {
            if ((old_pdpt[i] & (1ULL << 0)) && !(old_pdpt[i] & (1ULL << 7))) {

                uint64_t *old_pd = (uint64_t *)(old_pdpt[i] & 0x000FFFFFFFFFF000ULL);
                uint64_t new_pd_phys = pmm_alloc_frame();
                if (new_pd_phys == 0) return (struct address_space *)0;
                uint64_t *new_pd = (uint64_t *)new_pd_phys;
                for (int j = 0; j < 512; j++) {
                    new_pd[j] = old_pd[j];
                }
                new_pdpt[i] = new_pd_phys | (old_pdpt[i] & 0xFFF);
            } else {
                new_pdpt[i] = old_pdpt[i];
            }
        }

        space->pml4[0] = new_pdpt_phys | (kpml4[0] & 0xFFF);
    } else {
        space->pml4[0] = 0;
    }

    return space;
}

void vmm_free_address_space(struct address_space *space)
{
    if (!space) return;

    uint64_t *pml4 = space->pml4;
    if (!pml4) return;

    if (pml4[0] & (1ULL << 0)) {
        uint64_t *pdpt = (uint64_t *)(pml4[0] & 0x000FFFFFFFFFF000ULL);
        for (int i = 0; i < 512; i++) {
            if ((pdpt[i] & (1ULL << 0)) && !(pdpt[i] & (1ULL << 7))) {
                uint64_t pd_phys = pdpt[i] & 0x000FFFFFFFFFF000ULL;

                pmm_free_frame(pd_phys);
            }
        }
        pmm_free_frame((uint64_t)pdpt);
    }

    pmm_free_frame((uint64_t)pml4);

    space->pml4 = (uint64_t *)0;
}

uint64_t *vmm_get_pml4(struct address_space *space)
{
    if (!space) return (uint64_t *)0;
    return space->pml4;
}

int vmm_map_user_page(struct address_space *space, uint64_t vaddr,
                       uint64_t paddr, uint64_t flags)
{
    if (!space) return -1;
    return paging_map_page(space->pml4, vaddr, paddr, flags);
}

void vmm_switch_address_space(struct address_space *space)
{
    uint64_t pml4_phys = (uint64_t)space->pml4;
    extern void paging_load_cr3(uint64_t);
    paging_load_cr3(pml4_phys);
}
