#ifndef _AXIOM_VM_H
#define _AXIOM_VM_H

#include <types.h>

#define VMA_READ        (1 << 0)
#define VMA_WRITE       (1 << 1)
#define VMA_EXEC        (1 << 2)
#define VMA_USER        (1 << 3)
#define VMA_SHARED      (1 << 4)

#define VMA_ANON        0       
#define VMA_FILE        1       
#define VMA_STACK       2       
#define VMA_HEAP        3       

#define PTE_SWAPPED     (1ULL << 10)  

#define MAX_VMAS        64

#define SWAP_MAX_SLOTS  4096
#define SWAP_SLOT_SIZE  4096

struct vma {
    uint64_t base;              
    uint64_t size;              
    uint32_t flags;             
    uint32_t type;              
    int      fd;                
    uint64_t file_offset;       
    int      active;
};

struct address_space;
struct process;

struct vma *vma_find(struct address_space *as, uint64_t addr);
struct vma *vma_create(struct address_space *as, uint64_t base, uint64_t size,
                       uint32_t flags, uint32_t type);
void        vma_destroy(struct address_space *as, struct vma *v);

int  vm_handle_page_fault(uint64_t fault_addr, uint64_t error_code,
                          struct address_space *as);

uint64_t vm_brk(struct process *p, uint64_t new_brk);

uint64_t vm_mmap(struct process *p, uint64_t addr, uint64_t length,
                 uint32_t prot, int fd, uint64_t offset);
int      vm_munmap(struct process *p, uint64_t addr, uint64_t length);

void     swap_init(void);
int      swap_out_page(uint64_t *pml4, uint64_t vaddr);
int      swap_in_page(uint64_t *pml4, uint64_t vaddr, uint64_t *out_frame);

void     vm_buddy_init(void);
uint64_t vm_alloc_pages(uint64_t count);
void     vm_free_pages(uint64_t addr, uint64_t count);

#endif
