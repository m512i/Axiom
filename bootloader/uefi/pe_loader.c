typedef unsigned long long  UINT64;
typedef unsigned int        UINT32;
typedef unsigned short      UINT16;
typedef unsigned char       UINT8;
typedef long long           INT64;

#define NULL ((void*)0)

#define ELF_MAGIC       0x464C457F
#define ELFCLASS64      2
#define ELFDATA2LSB     1
#define ET_EXEC         2
#define EM_X86_64       62
#define PT_LOAD         1

typedef struct {
    UINT8   e_ident[16];
    UINT16  e_type;
    UINT16  e_machine;
    UINT32  e_version;
    UINT64  e_entry;
    UINT64  e_phoff;
    UINT64  e_shoff;
    UINT32  e_flags;
    UINT16  e_ehsize;
    UINT16  e_phentsize;
    UINT16  e_phnum;
    UINT16  e_shentsize;
    UINT16  e_shnum;
    UINT16  e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    UINT32  p_type;
    UINT32  p_flags;
    UINT64  p_offset;
    UINT64  p_vaddr;
    UINT64  p_paddr;
    UINT64  p_filesz;
    UINT64  p_memsz;
    UINT64  p_align;
} Elf64_Phdr;

static void *local_memcpy(void *dest, const void *src, UINT64 n)
{
    UINT8 *d = (UINT8 *)dest;
    const UINT8 *s = (const UINT8 *)src;
    while (n--) {
        *d++ = *s++;
    }
    return dest;
}

static void *local_memset(void *dest, int val, UINT64 n)
{
    UINT8 *d = (UINT8 *)dest;
    while (n--) {
        *d++ = (UINT8)val;
    }
    return dest;
}

int validate_elf64(const Elf64_Ehdr *ehdr)
{

    if (*(UINT32 *)ehdr->e_ident != ELF_MAGIC) {
        return -1;
    }

    if (ehdr->e_ident[4] != ELFCLASS64) {
        return -1;
    }

    if (ehdr->e_ident[5] != ELFDATA2LSB) {
        return -1;
    }

    if (ehdr->e_type != ET_EXEC) {
        return -1;
    }

    if (ehdr->e_machine != EM_X86_64) {
        return -1;
    }

    return 0;
}

int load_elf64(const void *file_data, UINT64 *entry_point)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)file_data;

    if (validate_elf64(ehdr) != 0) {
        return -1;
    }

    const UINT8 *base = (const UINT8 *)file_data;
    for (UINT16 i = 0; i < ehdr->e_phnum; i++) {
        const Elf64_Phdr *phdr = (const Elf64_Phdr *)(base + ehdr->e_phoff +
                                                       i * ehdr->e_phentsize);

        if (phdr->p_type != PT_LOAD) {
            continue;
        }

        UINT8 *dest = (UINT8 *)(UINT64)phdr->p_paddr;
        const UINT8 *src = base + phdr->p_offset;

        if (phdr->p_filesz > 0) {
            local_memcpy(dest, src, phdr->p_filesz);
        }

        if (phdr->p_memsz > phdr->p_filesz) {
            local_memset(dest + phdr->p_filesz, 0,
                         phdr->p_memsz - phdr->p_filesz);
        }
    }

    *entry_point = ehdr->e_entry;
    return 0;
}
