#include <mm.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define PAGE_SIZE       4096ULL
#define MAX_ORDER       11
#define MAX_BLOCK_SIZE  (PAGE_SIZE << (MAX_ORDER - 1))

struct buddy_node {
    struct buddy_node *next;
    struct buddy_node *prev;
};

struct buddy_allocator {
    struct buddy_node free_lists[MAX_ORDER];
    uint64_t          base_addr;
    uint64_t          total_pages;
    uint8_t          *order_map;
};

static struct buddy_allocator buddy;

static inline uint64_t buddy_block_size(int order)
{
    return PAGE_SIZE << order;
}

static inline uint64_t buddy_page_index(uint64_t addr)
{
    return (addr - buddy.base_addr) / PAGE_SIZE;
}

static inline uint64_t buddy_addr(uint64_t page_index)
{
    return buddy.base_addr + page_index * PAGE_SIZE;
}

static inline uint64_t buddy_of(uint64_t page_index, int order)
{
    return page_index ^ (1ULL << order); 
}

static int buddy_order_for_size(uint64_t size)
{
    int order = 0;
    uint64_t block = PAGE_SIZE;
    while (block < size && order < MAX_ORDER - 1) {
        block <<= 1;
        order++;
    }
    return order;
}

static void list_init(struct buddy_node *head)
{
    head->next = head;
    head->prev = head;
}

static int list_empty(struct buddy_node *head)
{
    return head->next == head;
}

static void list_add(struct buddy_node *head, struct buddy_node *node)
{
    node->next = head->next;
    node->prev = head;
    head->next->prev = node;
    head->next = node;
}

static void list_remove(struct buddy_node *node)
{
    node->prev->next = node->next;
    node->next->prev = node->prev;
    node->next = node;
    node->prev = node;
}

void buddy_init(uint64_t base, uint64_t size, uint8_t *order_map_storage)
{
    buddy.base_addr   = base;
    buddy.total_pages = size / PAGE_SIZE;
    buddy.order_map   = order_map_storage;

    for (int i = 0; i < MAX_ORDER; i++) {
        list_init(&buddy.free_lists[i]);
    }

    memset(buddy.order_map, 0xFF, buddy.total_pages);

    uint64_t remaining = buddy.total_pages;
    uint64_t page = 0;

    while (remaining > 0) {
        int order = MAX_ORDER - 1;
        while (order > 0) {
            uint64_t pages_in_block = 1ULL << order;
            if (pages_in_block <= remaining &&
                (page % pages_in_block) == 0) {
                break;
            }
            order--;
        }

        uint64_t pages_in_block = 1ULL << order;
        struct buddy_node *node = (struct buddy_node *)buddy_addr(page);
        list_add(&buddy.free_lists[order], node);
        buddy.order_map[page] = (uint8_t)order;

        page += pages_in_block;
        remaining -= pages_in_block;
    }

    kprintf("Buddy: Initialized %lu pages at %016lx\n",
            buddy.total_pages, base);
}

uint64_t buddy_alloc(int order)
{
    if (order >= MAX_ORDER) return 0;

    int current_order = order;
    while (current_order < MAX_ORDER &&
           list_empty(&buddy.free_lists[current_order])) {
        current_order++;
    }

    if (current_order >= MAX_ORDER) {
        return 0;
    }

    struct buddy_node *block = buddy.free_lists[current_order].next;
    list_remove(block);

    uint64_t addr = (uint64_t)block;
    uint64_t page = buddy_page_index(addr);

    while (current_order > order) {
        current_order--;
        uint64_t buddy_page = page + (1ULL << current_order);
        struct buddy_node *buddy_block = (struct buddy_node *)buddy_addr(buddy_page);
        list_add(&buddy.free_lists[current_order], buddy_block);
        buddy.order_map[buddy_page] = (uint8_t)current_order;
    }

    buddy.order_map[page] = (uint8_t)order;
    return addr;
}

void buddy_free(uint64_t addr, int order)
{
    if (order >= MAX_ORDER) return;

    uint64_t page = buddy_page_index(addr);

    while (order < MAX_ORDER - 1) {
        uint64_t buddy_page = buddy_of(page, order);

        if (buddy_page >= buddy.total_pages) break;
        if (buddy.order_map[buddy_page] != (uint8_t)order) break;

        struct buddy_node *buddy_block = (struct buddy_node *)buddy_addr(buddy_page);
        list_remove(buddy_block);

        if (buddy_page < page) {
            page = buddy_page;
        }

        order++;
    }

    buddy.order_map[page] = (uint8_t)order;
    struct buddy_node *node = (struct buddy_node *)buddy_addr(page);
    list_add(&buddy.free_lists[order], node);
}

uint64_t buddy_alloc_pages(uint64_t count)
{
    int order = buddy_order_for_size(count * PAGE_SIZE);
    return buddy_alloc(order);
}

void buddy_free_pages(uint64_t addr, uint64_t count)
{
    int order = buddy_order_for_size(count * PAGE_SIZE);
    buddy_free(addr, order);
}
