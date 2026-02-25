#include <interrupt.h>
#include <types.h>
#include <printf.h>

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

static interrupt_handler_t handlers[256] = { 0 };

extern void exception_handler(struct interrupt_frame *frame);

extern void lapic_eoi(void);

void register_interrupt_handler(uint8_t vector, interrupt_handler_t handler)
{
    handlers[vector] = handler;
}

void unregister_interrupt_handler(uint8_t vector)
{
    handlers[vector] = 0;
}

void interrupt_dispatch(struct interrupt_frame *frame)
{
    uint64_t vector = frame->vector;

    if (vector < 32) {
        exception_handler(frame);
        return;
    }

    if (handlers[vector]) {
        handlers[vector](frame);
    } else {

        kprintf("WARNING: Unhandled interrupt vector %lu\n", vector);
    }

    if (vector >= 32) {
        lapic_eoi();
    }
}

void interrupts_enable(void)
{
    __asm__ volatile ("sti");
}

void interrupts_disable(void)
{
    __asm__ volatile ("cli");
}

uint64_t interrupts_save_and_disable(void)
{
    uint64_t flags;
    __asm__ volatile (
        "pushfq\n"
        "pop %0\n"
        "cli"
        : "=r"(flags)
    );
    return flags;
}

void interrupts_restore(uint64_t flags)
{
    __asm__ volatile (
        "push %0\n"
        "popfq"
        :
        : "r"(flags)
        : "memory", "cc"
    );
}
