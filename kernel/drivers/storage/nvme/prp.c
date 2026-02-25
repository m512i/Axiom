#include <types.h>
#include <string.h>

#define PAGE_SIZE       4096ULL
#define KERNEL_VMA      0xFFFFFFFF80000000ULL
#define PRPS_PER_PAGE   (PAGE_SIZE / sizeof(uint64_t))

extern uint64_t pmm_alloc_frame(void);
extern void pmm_free_frame(uint64_t paddr);

uint64_t prp_build_list(uint64_t buffer_phys, uint64_t total_bytes)
{

    uint64_t num_pages = (total_bytes + PAGE_SIZE - 1) / PAGE_SIZE;

    if (num_pages <= 1) {

        return buffer_phys;
    }

    uint64_t list_phys = pmm_alloc_frame();
    if (list_phys == 0) return 0;

    uint64_t *list = (uint64_t *)(list_phys + KERNEL_VMA);
    memset(list, 0, PAGE_SIZE);

    uint64_t first_list_phys = list_phys;
    uint64_t entry_index = 0;

    for (uint64_t i = 0; i < num_pages; i++) {

        if (entry_index == PRPS_PER_PAGE - 1 && i < num_pages - 1) {

            uint64_t next_list_phys = pmm_alloc_frame();

            if (next_list_phys == 0) {
                uint64_t walk = first_list_phys;
                while (walk != 0) {
                    uint64_t *walk_list = (uint64_t *) (walk + KERNEL_VMA);
                    uint64_t next = walk_list[PRPS_PER_PAGE - 1];
                    pmm_free_frame(walk);
                    walk = next;
                }
                return 0;
            }

            list[entry_index] = next_list_phys;

            list = (uint64_t *)(next_list_phys + KERNEL_VMA);
            memset(list, 0, PAGE_SIZE);
            entry_index = 0;
        }

        list[entry_index] = buffer_phys + i * PAGE_SIZE;
        entry_index++;
    }

    return first_list_phys;
}

void prp_free_list(uint64_t list_phys, uint64_t num_pages)
{
    if (num_pages <= 1 || list_phys == 0) return;

    uint64_t remaining = num_pages;
    uint64_t current_list = list_phys;

    while (remaining > 0 && current_list != 0) {
        uint64_t *list = (uint64_t *)(current_list + KERNEL_VMA);
        uint64_t next_list = 0;

        uint64_t entries_in_page = remaining;
        if (entries_in_page >= PRPS_PER_PAGE) {

            entries_in_page = PRPS_PER_PAGE - 1;
            next_list = list[PRPS_PER_PAGE - 1];
        }

        remaining -= entries_in_page;

        pmm_free_frame(current_list);

        current_list = next_list;
    }
}

uint64_t prp_count_list_pages(uint64_t num_data_pages)
{
    if (num_data_pages <= 1) return 0;

    uint64_t list_pages = 0;
    uint64_t remaining = num_data_pages;

    while (remaining > 0) {
        list_pages++;
        if (remaining <= PRPS_PER_PAGE) {
            break;
        }
        remaining -= (PRPS_PER_PAGE - 1);
    }

    return list_pages;
}
