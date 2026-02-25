#ifndef _AXIOM_INTERRUPT_H
#define _AXIOM_INTERRUPT_H

#include <types.h>

struct interrupt_frame {
    uint64_t ds;
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector;
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
};

typedef void (*interrupt_handler_t)(struct interrupt_frame *frame);

void register_interrupt_handler(uint8_t vector, interrupt_handler_t handler);
void unregister_interrupt_handler(uint8_t vector);

void interrupt_dispatch(struct interrupt_frame *frame);

void exception_handler(struct interrupt_frame *frame);

void     interrupts_enable(void);
void     interrupts_disable(void);
uint64_t interrupts_save_and_disable(void);
void     interrupts_restore(uint64_t flags);

void exceptions_init(void);

#endif
