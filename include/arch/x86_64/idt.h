#ifndef _AXIOM_IDT_H
#define _AXIOM_IDT_H

#include <types.h>

#define IDT_GATE_INTERRUPT  0x8E       /* Present, DPL=0, 64 bit Interrupt Gate */
#define IDT_GATE_TRAP       0x8F       /* Present, DPL=0, 64 bit Trap Gate */
#define IDT_GATE_USER_INT   0xEE       /* Present, DPL=3, 64 bit Interrupt Gate */

#define IDT_ENTRIES         256

#define EXCEPTION_DE        0
#define EXCEPTION_DB        1
#define EXCEPTION_NMI       2
#define EXCEPTION_BP        3
#define EXCEPTION_OF        4
#define EXCEPTION_BR        5
#define EXCEPTION_UD        6
#define EXCEPTION_NM        7
#define EXCEPTION_DF        8
#define EXCEPTION_TS        10
#define EXCEPTION_NP        11
#define EXCEPTION_SS        12
#define EXCEPTION_GP        13
#define EXCEPTION_PF        14
#define EXCEPTION_MF        16
#define EXCEPTION_AC        17
#define EXCEPTION_MC        18
#define EXCEPTION_XM        19
#define EXCEPTION_VE        20
#define EXCEPTION_CP        21

#define IRQ_BASE            32
#define IRQ_TIMER           (IRQ_BASE + 0)
#define IRQ_KEYBOARD        (IRQ_BASE + 1)
#define IRQ_COM2            (IRQ_BASE + 3)
#define IRQ_COM1            (IRQ_BASE + 4)

#define SYSCALL_VECTOR      0x80

#define SPURIOUS_VECTOR     0xFF

void idt_init(void);
void idt_set_gate(uint8_t vector, uint64_t handler, uint16_t selector,
                  uint8_t ist, uint8_t type_attr);

void idt_flush(uint64_t idtr_addr);

#endif
