#include <idt.h>
#include <gdt.h>
#include <types.h>

#define IDT_GATE_INTERRUPT  0x8E
#define IDT_GATE_TRAP       0x8F
#define IDT_GATE_USER_INT   0xEE

#define IDT_ENTRIES 256

struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  ist;
    uint8_t  type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed));

struct idt_pointer {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static struct idt_entry idt[IDT_ENTRIES] __attribute__((aligned(16)));
static struct idt_pointer idtr;

extern void idt_flush(uint64_t idtr_addr);

extern void *isr_stub_table[IDT_ENTRIES];

void idt_set_gate(uint8_t vector, uint64_t handler, uint16_t selector,
                  uint8_t ist, uint8_t type_attr)
{
    idt[vector].offset_low  = (uint16_t)(handler & 0xFFFF);
    idt[vector].offset_mid  = (uint16_t)((handler >> 16) & 0xFFFF);
    idt[vector].offset_high = (uint32_t)((handler >> 32) & 0xFFFFFFFF);
    idt[vector].selector    = selector;
    idt[vector].ist         = ist & 0x07;
    idt[vector].type_attr   = type_attr;
    idt[vector].reserved    = 0;
}

void idt_init(void)
{

    for (int i = 0; i < IDT_ENTRIES; i++) {
        idt_set_gate(i, 0, 0, 0, 0);
    }

    for (int i = 0; i < 32; i++) {
        uint8_t ist = 0;

        if (i == 8) {
            ist = 1;
        }

        if (i == 2) {
            ist = 2;
        }

        idt_set_gate(i, (uint64_t)isr_stub_table[i],
                     GDT_KERNEL_CODE_SELECTOR, ist, IDT_GATE_INTERRUPT);
    }

    for (int i = 32; i < 64; i++) {
        idt_set_gate(i, (uint64_t)isr_stub_table[i],
                     GDT_KERNEL_CODE_SELECTOR, 0, IDT_GATE_INTERRUPT);
    }

    idt_set_gate(0x80, (uint64_t)isr_stub_table[0x80],
                 GDT_KERNEL_CODE_SELECTOR, 0, IDT_GATE_USER_INT);

    idtr.limit = (uint16_t)(sizeof(idt) - 1);
    idtr.base  = (uint64_t)&idt;

    idt_flush((uint64_t)&idtr);
}
