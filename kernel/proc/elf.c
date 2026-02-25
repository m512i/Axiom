#include <process.h>
#include <vm.h>
#include <types.h>
#include <printf.h>
#include <string.h>
#include <log.h>

#define KERNEL_VMA  0xFFFFFFFF80000000ULL

struct elf64_hdr {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} __attribute__((packed));

struct elf64_phdr {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} __attribute__((packed));

#define EI_MAG0         0
#define ELFMAG0         0x7F
#define ELFMAG1         'E'
#define ELFMAG2         'L'
#define ELFMAG3         'F'
#define ELFCLASS64      2
#define ELFDATA2LSB     1
#define ET_EXEC         2
#define EM_X86_64       62
#define PT_LOAD         1

#define PF_X            0x1
#define PF_W            0x2
#define PF_R            0x4

extern uint64_t pmm_alloc_frame(void);
extern int vmm_map_user_page(struct address_space *space, uint64_t vaddr,
                              uint64_t paddr, uint64_t flags);

static int elf_validate(const struct elf64_hdr *hdr, uint64_t size)
{
    if (size < sizeof(struct elf64_hdr)) return -1;

    if (hdr->e_ident[EI_MAG0] != ELFMAG0 ||
        hdr->e_ident[1] != ELFMAG1 ||
        hdr->e_ident[2] != ELFMAG2 ||
        hdr->e_ident[3] != ELFMAG3) {
        LOG_ERROR("ELF", "Invalid magic");
        return -1;
    }

    if (hdr->e_ident[4] != ELFCLASS64) {
        LOG_ERROR("ELF", "Not ELF64");
        return -1;
    }

    if (hdr->e_ident[5] != ELFDATA2LSB) {
        LOG_ERROR("ELF", "Not little-endian");
        return -1;
    }

    if (hdr->e_type != ET_EXEC) {
        LOG_ERROR("ELF", "Not an executable (type=%u)", hdr->e_type);
        return -1;
    }

    if (hdr->e_machine != EM_X86_64) {
        LOG_ERROR("ELF", "Not x86_64 (machine=%u)", hdr->e_machine);
        return -1;
    }

    return 0;
}

int elf_load(struct process *proc, const void *elf_data, uint64_t elf_size)
{
    const struct elf64_hdr *hdr = (const struct elf64_hdr *)elf_data;

    if (elf_validate(hdr, elf_size) != 0) return -1;

    struct address_space *space = proc->addr_space;

    const uint8_t *base = (const uint8_t *)elf_data;
    uint64_t highest_addr = 0;

    LOG_INFO("ELF", "Loading %u program headers, entry=%016lx",
             hdr->e_phnum, hdr->e_entry);

    for (uint16_t i = 0; i < hdr->e_phnum; i++) {
        const struct elf64_phdr *phdr = (const struct elf64_phdr *)
            (base + hdr->e_phoff + i * hdr->e_phentsize);

        if (phdr->p_type != PT_LOAD) continue;

        if (phdr->p_offset + phdr->p_filesz > elf_size) {
            LOG_ERROR("ELF", "Segment %u exceeds file bounds", i);
            return -1;
        }

        if (phdr->p_vaddr >= 0xFFFF800000000000ULL) {
            LOG_ERROR("ELF", "Segment %u maps to kernel space", i);
            return -1;
        }

        LOG_INFO("ELF", "  LOAD: vaddr=%016lx memsz=%lu filesz=%lu flags=%x",
                 phdr->p_vaddr, phdr->p_memsz, phdr->p_filesz, phdr->p_flags);

        uint64_t pte_flags = (1ULL << 0) | (1ULL << 2);
        if (phdr->p_flags & PF_W) pte_flags |= (1ULL << 1);

        uint64_t seg_start = phdr->p_vaddr & ~0xFFFULL;
        uint64_t seg_end = (phdr->p_vaddr + phdr->p_memsz + 0xFFF) & ~0xFFFULL;

        for (uint64_t va = seg_start; va < seg_end; va += 4096) {
            uint64_t frame = pmm_alloc_frame();
            if (frame == 0) {
                LOG_ERROR("ELF", "Out of memory mapping segment");
                return -1;
            }

            memset((void *)(frame + KERNEL_VMA), 0, 4096);

            uint64_t page_offset_in_seg = va - phdr->p_vaddr;
            if (va >= phdr->p_vaddr && page_offset_in_seg < phdr->p_filesz) {

                uint64_t copy_start = 0;
                if (va < phdr->p_vaddr) {
                    copy_start = phdr->p_vaddr - va;
                }
                uint64_t file_off = (va - phdr->p_vaddr) + phdr->p_offset;
                if (va < phdr->p_vaddr) {
                    file_off = phdr->p_offset;
                }
                uint64_t copy_len = 4096 - copy_start;
                uint64_t remaining = phdr->p_filesz - (va - phdr->p_vaddr);
                if (va < phdr->p_vaddr) remaining = phdr->p_filesz;
                if (copy_len > remaining) copy_len = remaining;

                memcpy((void *)(frame + KERNEL_VMA + copy_start),
                       base + file_off, copy_len);
            } else if (va < phdr->p_vaddr) {

                uint64_t offset_in_page = phdr->p_vaddr - va;
                uint64_t copy_len = 4096 - offset_in_page;
                if (copy_len > phdr->p_filesz) copy_len = phdr->p_filesz;
                memcpy((void *)(frame + KERNEL_VMA + offset_in_page),
                       base + phdr->p_offset, copy_len);
            }

            if (vmm_map_user_page(space, va, frame, pte_flags) != 0) {
                LOG_ERROR("ELF", "Failed to map page at %016lx", va);
                return -1;
            }
        }

        uint32_t vma_flags = VMA_USER;
        if (phdr->p_flags & PF_R) vma_flags |= VMA_READ;
        if (phdr->p_flags & PF_W) vma_flags |= VMA_WRITE;
        if (phdr->p_flags & PF_X) vma_flags |= VMA_EXEC;
        vma_create(space, seg_start, seg_end - seg_start, vma_flags, VMA_ANON);

        uint64_t seg_top = phdr->p_vaddr + phdr->p_memsz;
        if (seg_top > highest_addr) highest_addr = seg_top;
    }

    proc->entry_point = hdr->e_entry;
    proc->brk = (highest_addr + 0xFFF) & ~0xFFFULL;

    LOG_OK("ELF", "Loaded: entry=%016lx, brk=%016lx", proc->entry_point, proc->brk);
    return 0;
}
