#ifndef _AXIOM_GDT_H
#define _AXIOM_GDT_H

#include <types.h>

#define GDT_NULL_INDEX          0
#define GDT_KERNEL_CODE_INDEX   1
#define GDT_KERNEL_DATA_INDEX   2
#define GDT_USER_DATA_INDEX     3
#define GDT_USER_CODE_INDEX     4
#define GDT_TSS_INDEX           5      /* TSS takes 2 slots (5 and 6) */

#define GDT_KERNEL_CODE_SELECTOR  0x08
#define GDT_KERNEL_DATA_SELECTOR  0x10
#define GDT_USER_DATA_SELECTOR    0x18
#define GDT_USER_CODE_SELECTOR    0x20
#define GDT_TSS_SELECTOR          0x28

#define GDT_ACCESS_PRESENT      (1 << 7)
#define GDT_ACCESS_DPL0         (0 << 5)
#define GDT_ACCESS_DPL3         (3 << 5)
#define GDT_ACCESS_SEGMENT      (1 << 4)
#define GDT_ACCESS_EXEC         (1 << 3)
#define GDT_ACCESS_RW           (1 << 1)

#define GDT_GRAN_LONG_MODE      0x20   /* L=1, D=0 for 64 bit */

void gdt_init(void);
void gdt_set_tss(uint64_t base, uint32_t limit);

void gdt_flush(uint64_t gdtr_addr);

#endif
