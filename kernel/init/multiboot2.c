#include <types.h>
#include <mm.h>
#include <printf.h>

#define MB2_TAG_END         0
#define MB2_TAG_CMDLINE     1
#define MB2_TAG_BOOTLOADER  2
#define MB2_TAG_MODULE      3
#define MB2_TAG_BASIC_MEM   4
#define MB2_TAG_BOOTDEV     5
#define MB2_TAG_MMAP        6
#define MB2_TAG_VBE         7
#define MB2_TAG_FRAMEBUFFER 8
#define MB2_TAG_ELF_SECT    9
#define MB2_TAG_APM         10
#define MB2_TAG_ACPI_OLD    14
#define MB2_TAG_ACPI_NEW    15

#define MB2_MMAP_AVAILABLE          1
#define MB2_MMAP_RESERVED           2
#define MB2_MMAP_ACPI_RECLAIMABLE   3
#define MB2_MMAP_ACPI_NVS           4
#define MB2_MMAP_BAD                5

struct mb2_tag {
    uint32_t type;
    uint32_t size;
};

struct mb2_tag_mmap {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;

};

struct mb2_mmap_entry {
    uint64_t base_addr;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
};

struct mb2_tag_acpi {
    uint32_t type;
    uint32_t size;

};

#define MAX_MMAP_ENTRIES 64

static struct mmap_entry parsed_mmap[MAX_MMAP_ENTRIES];
static uint32_t parsed_mmap_count = 0;

static uint64_t rsdp_address = 0;

extern char _text_start[];
extern char _kernel_end[];
extern char _boot_page_tables_end[];

uint32_t multiboot2_parse(uint64_t mb2_info_addr)
{
    if (mb2_info_addr == 0) {
        kprintf("MB2: No boot info provided\n");
        return 0;
    }

    uint8_t *base = (uint8_t *)(uintptr_t)mb2_info_addr;

    uint32_t total_size = *(uint32_t *)base;

    kprintf("MB2: Boot info at 0x%lx, size=%u bytes\n",
            mb2_info_addr, total_size);

    uint8_t *ptr = base + 8;
    uint8_t *end = base + total_size;

    parsed_mmap_count = 0;

    while (ptr < end) {
        struct mb2_tag *tag = (struct mb2_tag *)ptr;

        if (tag->type == MB2_TAG_END) {
            break;
        }

        switch (tag->type) {
        case MB2_TAG_MMAP: {
            struct mb2_tag_mmap *mmap_tag = (struct mb2_tag_mmap *)tag;
            uint32_t entry_size = mmap_tag->entry_size;
            uint8_t *entry_ptr = (uint8_t *)mmap_tag + 16;
            uint8_t *entries_end = (uint8_t *)mmap_tag + mmap_tag->size;

            kprintf("MB2: Memory map (entry_size=%u):\n", entry_size);

            while (entry_ptr < entries_end &&
                   parsed_mmap_count < MAX_MMAP_ENTRIES) {
                struct mb2_mmap_entry *e = (struct mb2_mmap_entry *)entry_ptr;

                const char *type_str;
                switch (e->type) {
                    case MB2_MMAP_AVAILABLE:        type_str = "Available"; break;
                    case MB2_MMAP_RESERVED:         type_str = "Reserved";  break;
                    case MB2_MMAP_ACPI_RECLAIMABLE: type_str = "ACPI Recl"; break;
                    case MB2_MMAP_ACPI_NVS:         type_str = "ACPI NVS";  break;
                    case MB2_MMAP_BAD:              type_str = "Bad";       break;
                    default:                        type_str = "Unknown";   break;
                }

                kprintf("  %016lx - %016lx  %s\n",
                        e->base_addr,
                        e->base_addr + e->length,
                        type_str);

                parsed_mmap[parsed_mmap_count].base   = e->base_addr;
                parsed_mmap[parsed_mmap_count].length  = e->length;
                parsed_mmap[parsed_mmap_count].type    = e->type;
                parsed_mmap[parsed_mmap_count].acpi_attrs = 0;
                parsed_mmap_count++;

                entry_ptr += entry_size;
            }
            break;
        }

        case MB2_TAG_ACPI_OLD:
        case MB2_TAG_ACPI_NEW: {
            struct mb2_tag_acpi *acpi = (struct mb2_tag_acpi *)tag;
            rsdp_address = (uint64_t)(uintptr_t)((uint8_t *)acpi + 8);
            kprintf("MB2: ACPI RSDP at 0x%lx\n", rsdp_address);
            break;
        }

        case MB2_TAG_CMDLINE:
            kprintf("MB2: Command line: %s\n", (char *)(ptr + 8));
            break;

        case MB2_TAG_BOOTLOADER:
            kprintf("MB2: Bootloader: %s\n", (char *)(ptr + 8));
            break;

        default:
            break;
        }

        uint32_t advance = (tag->size + 7) & ~7u;
        if (advance < 8) advance = 8;
        ptr += advance;
    }

    kprintf("MB2: Found %u memory map entries\n", parsed_mmap_count);
    return parsed_mmap_count;
}

struct mmap_entry *multiboot2_get_mmap(void)
{
    return parsed_mmap;
}

uint32_t multiboot2_get_mmap_count(void)
{
    return parsed_mmap_count;
}

uint64_t multiboot2_get_rsdp(void)
{
    return rsdp_address;
}

uint64_t multiboot2_get_kernel_phys_start(void)
{

    return 0x100000ULL;
}

uint64_t multiboot2_get_kernel_phys_end(void)
{

    uint64_t boot_end = (uint64_t)(uintptr_t)_boot_page_tables_end;
    uint64_t kernel_end = (uint64_t)(uintptr_t)_kernel_end - 0xFFFFFFFF80000000ULL;
    return (boot_end > kernel_end) ? boot_end : kernel_end;
}