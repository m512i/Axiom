#include <gdt.h>
#include <types.h>

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_middle;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} __attribute__((packed));

struct gdt_tss_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_middle;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
    uint32_t base_upper;
    uint32_t reserved;
} __attribute__((packed));

struct gdt_pointer {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

#define GDT_ENTRIES 9

static struct gdt_entry gdt[GDT_ENTRIES] __attribute__((aligned(16)));
struct gdt_pointer gdtr;

extern void gdt_flush(uint64_t gdtr_addr);

static void gdt_set_entry(int index, uint32_t base, uint32_t limit,
                           uint8_t access, uint8_t granularity)
{
    gdt[index].base_low    = (uint16_t)(base & 0xFFFF);
    gdt[index].base_middle = (uint8_t)((base >> 16) & 0xFF);
    gdt[index].base_high   = (uint8_t)((base >> 24) & 0xFF);
    gdt[index].limit_low   = (uint16_t)(limit & 0xFFFF);
    gdt[index].granularity = (uint8_t)((limit >> 16) & 0x0F);
    gdt[index].granularity |= (granularity & 0xF0);
    gdt[index].access      = access;
}

void gdt_set_tss(uint64_t base, uint32_t limit)
{
    struct gdt_tss_entry *tss_entry = (struct gdt_tss_entry *)&gdt[GDT_TSS_INDEX];

    tss_entry->limit_low   = (uint16_t)(limit & 0xFFFF);
    tss_entry->base_low    = (uint16_t)(base & 0xFFFF);
    tss_entry->base_middle = (uint8_t)((base >> 16) & 0xFF);
    tss_entry->access      = 0x89; 
    tss_entry->granularity = (uint8_t)((limit >> 16) & 0x0F);
    tss_entry->base_high   = (uint8_t)((base >> 24) & 0xFF);
    tss_entry->base_upper  = (uint32_t)((base >> 32) & 0xFFFFFFFF);
    tss_entry->reserved    = 0;
}

void gdt_init(void)
{

    gdt_set_entry(0, 0, 0, 0, 0);                          /* null */
    gdt_set_entry(GDT_KERNEL_CODE_INDEX, 0, 0, 0x9A, 0x20); /* ring 0 code, L=1 (64-bit) */
    gdt_set_entry(GDT_KERNEL_DATA_INDEX, 0, 0, 0x92, 0x00); /* ring 0 data */
    gdt_set_entry(GDT_USER_DATA_INDEX, 0, 0, 0xF2, 0x00);   /* ring 3 data */
    gdt_set_entry(GDT_USER_CODE_INDEX, 0, 0, 0xFA, 0x20);   /* ring 3 code, L=1 (64-bit) */

    gdtr.limit = (uint16_t)(sizeof(gdt) - 1);
    gdtr.base  = (uint64_t)&gdt;

    gdt_flush((uint64_t)&gdtr);
}
