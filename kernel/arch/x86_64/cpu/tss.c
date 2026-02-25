#include <tss.h>
#include <gdt.h>
#include <types.h>

struct tss {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iopb_offset;
} __attribute__((packed));

#define IST_STACK_SIZE  8192

static uint8_t ist1_stack[IST_STACK_SIZE] __attribute__((aligned(16)));
static uint8_t ist2_stack[IST_STACK_SIZE] __attribute__((aligned(16)));

#define KERNEL_STACK_SIZE 16384
static uint8_t kernel_stack[KERNEL_STACK_SIZE] __attribute__((aligned(16)));

static struct tss tss __attribute__((aligned(16)));

extern void tss_flush(uint16_t selector);

void tss_init(void)
{

    uint8_t *p = (uint8_t *)&tss;
    for (uint64_t i = 0; i < sizeof(struct tss); i++) {
        p[i] = 0;
    }

    tss.rsp0 = (uint64_t)&kernel_stack[KERNEL_STACK_SIZE];

    tss.ist1 = (uint64_t)&ist1_stack[IST_STACK_SIZE];
    tss.ist2 = (uint64_t)&ist2_stack[IST_STACK_SIZE];

    tss.iopb_offset = sizeof(struct tss);

    gdt_set_tss((uint64_t)&tss, sizeof(struct tss) - 1);

    tss_flush(GDT_TSS_SELECTOR);
}

void tss_set_rsp0(uint64_t rsp0)
{
    tss.rsp0 = rsp0;
}
