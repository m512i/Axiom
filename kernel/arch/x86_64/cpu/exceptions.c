#include <idt.h>
#include <types.h>
#include <printf.h>
#include <vm.h>
#include <process.h>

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

static const char *exception_names[] = {
    "Division Error",
    "Debug",
    "Non-Maskable Interrupt",
    "Breakpoint",
    "Overflow",
    "Bound Range Exceeded",
    "Invalid Opcode",
    "Device Not Available",
    "Double Fault",
    "Coprocessor Segment Overrun",
    "Invalid TSS",
    "Segment Not Present",
    "Stack-Segment Fault",
    "General Protection Fault",
    "Page Fault",
    "Reserved",
    "x87 Floating-Point Exception",
    "Alignment Check",
    "Machine Check",
    "SIMD Floating-Point Exception",
    "Virtualization Exception",
    "Control Protection Exception",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Reserved", "Reserved"
};

static void dump_registers(const struct interrupt_frame *frame)
{
    kprintf("  RAX=%016lx  RBX=%016lx  RCX=%016lx\n",
            frame->rax, frame->rbx, frame->rcx);
    kprintf("  RDX=%016lx  RSI=%016lx  RDI=%016lx\n",
            frame->rdx, frame->rsi, frame->rdi);
    kprintf("  RBP=%016lx  RSP=%016lx  RIP=%016lx\n",
            frame->rbp, frame->rsp, frame->rip);
    kprintf("  R8 =%016lx  R9 =%016lx  R10=%016lx\n",
            frame->r8, frame->r9, frame->r10);
    kprintf("  R11=%016lx  R12=%016lx  R13=%016lx\n",
            frame->r11, frame->r12, frame->r13);
    kprintf("  R14=%016lx  R15=%016lx\n",
            frame->r14, frame->r15);
    kprintf("  CS=%04lx  SS=%04lx  RFLAGS=%016lx\n",
            frame->cs, frame->ss, frame->rflags);
}

static int page_fault_handler(const struct interrupt_frame *frame)
{
    uint64_t cr2;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));

    struct process *p = process_get_current();
    if (p && p->addr_space) {
        int result = vm_handle_page_fault(cr2, frame->error_code,
                                           (struct address_space *)p->addr_space);
        if (result == 0) {
            return 1;
        }

        if (frame->error_code & 0x04) {
            kprintf("SEGFAULT: PID %u '%s' at %016lx (error %016lx)\n",
                    p->pid, p->name, cr2, frame->error_code);
            process_exit(128 + 11);
            return 1;
        }
    }

    kprintf("PAGE FAULT at virtual address: %016lx\n", cr2);
    kprintf("  Error code: %016lx\n", frame->error_code);
    kprintf("  Flags: %s %s %s %s %s\n",
            (frame->error_code & 0x01) ? "PRESENT"     : "NOT_PRESENT",
            (frame->error_code & 0x02) ? "WRITE"       : "READ",
            (frame->error_code & 0x04) ? "USER"        : "SUPERVISOR",
            (frame->error_code & 0x08) ? "RESERVED_BIT": "",
            (frame->error_code & 0x10) ? "INSTRUCTION" : "DATA");
    return 0;
}

void exception_handler(struct interrupt_frame *frame)
{
    uint64_t vector = frame->vector;

    if (vector >= 32) {
        return;
    }

    if (vector == 14) {
        if (page_fault_handler(frame)) {
            return;
        }
    }

    kprintf("\n=== KERNEL EXCEPTION: %s (vector %lu) ===\n",
            exception_names[vector], vector);

    if (frame->error_code != 0 || vector == 8 || vector == 10 ||
        vector == 11 || vector == 12 || vector == 13 || vector == 14) {
        kprintf("  Error code: %016lx\n", frame->error_code);
    }

    dump_registers(frame);

    if (vector == 8 || vector == 18) {
        kprintf("FATAL: Unrecoverable exception. System halted.\n");
        __asm__ volatile ("cli; hlt");
        for (;;) {}
    }

    kprintf("System halted.\n");
    __asm__ volatile ("cli; hlt");
    for (;;) {}
}
