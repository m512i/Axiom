#include <panic.h>
#include <printf.h>
#include <types.h>

#define VGA_BUFFER      0xFFFFFFFF800B8000ULL
#define VGA_WIDTH       80
#define VGA_HEIGHT      25

#define PANIC_HEADER_ATTR   0x4F
#define PANIC_LABEL_ATTR    0x4E
#define PANIC_VALUE_ATTR    0x4F
#define PANIC_MSG_ATTR      0x4F
#define PANIC_TRACE_ATTR    0x47
#define PANIC_DIM_ATTR      0x48
#define PANIC_BORDER_ATTR   0x4C

extern void vga_set_color(uint8_t fg, uint8_t bg);
extern void vga_putchar(char c);
extern void uart_putchar(char c);
extern volatile uint64_t scheduler_ticks;
extern uint64_t scheduler_get_current_tid(void);

struct panic_regs {
    uint64_t rax, rbx, rcx, rdx;
    uint64_t rsi, rdi, rbp, rsp;
    uint64_t r8,  r9,  r10, r11;
    uint64_t r12, r13, r14, r15;
    uint64_t rip, rflags, cr0, cr2, cr3, cr4;
};

static void capture_registers(struct panic_regs *regs)
{
    __asm__ volatile (
        "movq %%rax, %0\n"
        "movq %%rbx, %1\n"
        "movq %%rcx, %2\n"
        "movq %%rdx, %3\n"
        : "=m"(regs->rax), "=m"(regs->rbx), "=m"(regs->rcx), "=m"(regs->rdx)
    );
    __asm__ volatile (
        "movq %%rsi, %0\n"
        "movq %%rdi, %1\n"
        "movq %%rbp, %2\n"
        "movq %%rsp, %3\n"
        : "=m"(regs->rsi), "=m"(regs->rdi), "=m"(regs->rbp), "=m"(regs->rsp)
    );
    __asm__ volatile (
        "movq %%r8,  %0\n"
        "movq %%r9,  %1\n"
        "movq %%r10, %2\n"
        "movq %%r11, %3\n"
        : "=m"(regs->r8), "=m"(regs->r9), "=m"(regs->r10), "=m"(regs->r11)
    );
    __asm__ volatile (
        "movq %%r12, %0\n"
        "movq %%r13, %1\n"
        "movq %%r14, %2\n"
        "movq %%r15, %3\n"
        : "=m"(regs->r12), "=m"(regs->r13), "=m"(regs->r14), "=m"(regs->r15)
    );

    regs->rip = (uint64_t)__builtin_return_address(0);

    uint64_t rflags;
    __asm__ volatile ("pushfq; popq %0" : "=r"(rflags));
    regs->rflags = rflags;

    __asm__ volatile ("movq %%cr0, %0" : "=r"(regs->cr0));
    __asm__ volatile ("movq %%cr2, %0" : "=r"(regs->cr2));
    __asm__ volatile ("movq %%cr3, %0" : "=r"(regs->cr3));
    __asm__ volatile ("movq %%cr4, %0" : "=r"(regs->cr4));
}

static uint16_t *panic_vga = (uint16_t *)VGA_BUFFER;
static int panic_row = 0;
static int panic_col = 0;

static void panic_clear(void)
{
    for (int i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        panic_vga[i] = (uint16_t)(' ' | (PANIC_HEADER_ATTR << 8));
    }
    panic_row = 0;
    panic_col = 0;
}

static void panic_putc(char c, uint8_t attr)
{
    if (c == '\n') {
        panic_col = 0;
        panic_row++;
        return;
    }
    if (panic_row >= VGA_HEIGHT) return;
    panic_vga[panic_row * VGA_WIDTH + panic_col] = (uint16_t)c | ((uint16_t)attr << 8);
    panic_col++;
    if (panic_col >= VGA_WIDTH) {
        panic_col = 0;
        panic_row++;
    }
}

static void panic_puts(const char *s, uint8_t attr)
{
    while (*s) {
        panic_putc(*s++, attr);
    }
}

static void panic_newline(void)
{
    panic_col = 0;
    panic_row++;
}

static void panic_hex(uint64_t val, int digits, uint8_t attr)
{
    static const char hex[] = "0123456789ABCDEF";
    for (int i = (digits - 1) * 4; i >= 0; i -= 4) {
        panic_putc(hex[(val >> i) & 0xF], attr);
    }
}

static void panic_reg(const char *name, uint64_t val)
{
    panic_puts("  ", PANIC_DIM_ATTR);
    panic_puts(name, PANIC_LABEL_ATTR);
    panic_puts("  0x", PANIC_DIM_ATTR);
    panic_hex(val, 16, PANIC_VALUE_ATTR);
}

static void panic_fill_line(uint8_t attr)
{
    while (panic_col < VGA_WIDTH) {
        panic_putc(' ', attr);
    }
}

static void serial_str(const char *s)
{
    while (*s) uart_putchar(*s++);
}

static void serial_hex(uint64_t val, int digits)
{
    static const char hex[] = "0123456789ABCDEF";
    for (int i = (digits - 1) * 4; i >= 0; i -= 4) {
        uart_putchar(hex[(val >> i) & 0xF]);
    }
}

static void kpanic_impl(const char *file, int line,
                          const char *fmt, __builtin_va_list args)
{

    __asm__ volatile ("cli");

    struct panic_regs regs;
    capture_registers(&regs);

    panic_clear();

    panic_puts("  ", PANIC_BORDER_ATTR);
    for (int i = 0; i < 76; i++) panic_putc(0xCD, PANIC_BORDER_ATTR);
    panic_fill_line(PANIC_BORDER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_puts("  KERNEL PANIC", PANIC_HEADER_ATTR);

    while (panic_col < 78) panic_putc(' ', PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_BORDER_ATTR);
    for (int i = 0; i < 76; i++) panic_putc(0xC4, PANIC_DIM_ATTR);
    panic_fill_line(PANIC_BORDER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_puts("  ", PANIC_MSG_ATTR);

    char msg_buf[256];

    {

        extern int ksprintf(char *buf, const char *fmt, ...);

        int pos = 0;

        const char *p = fmt;
        while (*p && pos < 250) {
            if (*p == '%') {

                msg_buf[pos++] = '?';
                p++;
                if (*p) p++;
            } else {
                msg_buf[pos++] = *p++;
            }
        }
        msg_buf[pos] = '\0';
    }

    {
        static char panic_msg[256];
        static int panic_msg_pos;
        panic_msg_pos = 0;

        const char *src = fmt;
        int i = 0;

        while (*src && i < 250) {
            panic_msg[i++] = *src++;
        }
        panic_msg[i] = '\0';

        panic_puts(panic_msg, PANIC_MSG_ATTR);
    }

    while (panic_col < 78) panic_putc(' ', PANIC_MSG_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_fill_line(PANIC_HEADER_ATTR);

    if (file) {
        panic_puts("  ", PANIC_HEADER_ATTR);
        panic_putc(0xBA, PANIC_BORDER_ATTR);
        panic_puts("  at ", PANIC_DIM_ATTR);
        panic_puts(file, PANIC_TRACE_ATTR);
        panic_putc(':', PANIC_DIM_ATTR);

        {
            char lbuf[12];
            int lp = 0;
            int tmp = line;
            if (tmp == 0) { lbuf[lp++] = '0'; }
            else {
                char rev[12]; int rp = 0;
                while (tmp > 0) { rev[rp++] = '0' + (tmp % 10); tmp /= 10; }
                while (rp > 0) lbuf[lp++] = rev[--rp];
            }
            lbuf[lp] = '\0';
            panic_puts(lbuf, PANIC_TRACE_ATTR);
        }
        while (panic_col < 78) panic_putc(' ', PANIC_HEADER_ATTR);
        panic_putc(0xBA, PANIC_BORDER_ATTR);
        panic_fill_line(PANIC_HEADER_ATTR);
    }

    panic_puts("  ", PANIC_BORDER_ATTR);
    for (int i = 0; i < 76; i++) panic_putc(0xC4, PANIC_DIM_ATTR);
    panic_fill_line(PANIC_BORDER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("RAX", regs.rax);
    panic_reg("RBX", regs.rbx);
    panic_reg("RCX", regs.rcx);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("RDX", regs.rdx);
    panic_reg("RSI", regs.rsi);
    panic_reg("RDI", regs.rdi);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("RBP", regs.rbp);
    panic_reg("RSP", regs.rsp);
    panic_reg("RIP", regs.rip);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("R8 ", regs.r8);
    panic_reg("R9 ", regs.r9);
    panic_reg("R10", regs.r10);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("R11", regs.r11);
    panic_reg("R12", regs.r12);
    panic_reg("R13", regs.r13);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("R14", regs.r14);
    panic_reg("R15", regs.r15);
    panic_reg("FLG", regs.rflags);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_BORDER_ATTR);
    for (int i = 0; i < 76; i++) panic_putc(0xC4, PANIC_DIM_ATTR);
    panic_fill_line(PANIC_BORDER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("CR0", regs.cr0);
    panic_reg("CR2", regs.cr2);
    panic_reg("CR3", regs.cr3);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_reg("CR4", regs.cr4);
    panic_puts("  ", PANIC_DIM_ATTR);
    panic_puts("TID  ", PANIC_LABEL_ATTR);
    {
        uint64_t tid = scheduler_get_current_tid();
        panic_hex(tid, 4, PANIC_VALUE_ATTR);
    }
    panic_puts("              ", PANIC_HEADER_ATTR);
    panic_puts("  ", PANIC_DIM_ATTR);
    panic_puts("TICK ", PANIC_LABEL_ATTR);
    panic_hex(scheduler_ticks, 8, PANIC_VALUE_ATTR);
    panic_fill_line(PANIC_HEADER_ATTR);

    panic_puts("  ", PANIC_BORDER_ATTR);
    for (int i = 0; i < 76; i++) panic_putc(0xC4, PANIC_DIM_ATTR);
    panic_fill_line(PANIC_BORDER_ATTR);

    panic_puts("  ", PANIC_HEADER_ATTR);
    panic_putc(0xBA, PANIC_BORDER_ATTR);
    panic_puts("  Stack trace:", PANIC_LABEL_ATTR);
    panic_fill_line(PANIC_HEADER_ATTR);

    uint64_t *rbp = (uint64_t *)regs.rbp;
    for (int frame = 0; frame < 6 && panic_row < VGA_HEIGHT - 2; frame++) {
        if ((uint64_t)rbp < 0xFFFF800000000000ULL) break;
        if ((uint64_t)rbp == 0) break;

        uint64_t ret_addr = rbp[1];
        if (ret_addr == 0) break;

        panic_puts("  ", PANIC_HEADER_ATTR);
        panic_putc(0xBA, PANIC_BORDER_ATTR);
        panic_puts("    #", PANIC_DIM_ATTR);
        panic_putc('0' + frame, PANIC_DIM_ATTR);
        panic_puts("  0x", PANIC_DIM_ATTR);
        panic_hex(ret_addr, 16, PANIC_TRACE_ATTR);
        panic_fill_line(PANIC_HEADER_ATTR);

        rbp = (uint64_t *)rbp[0];
    }

    while (panic_row < VGA_HEIGHT - 2) {
        panic_puts("  ", PANIC_HEADER_ATTR);
        panic_putc(0xBA, PANIC_BORDER_ATTR);
        while (panic_col < 78) panic_putc(' ', PANIC_HEADER_ATTR);
        panic_putc(0xBA, PANIC_BORDER_ATTR);
        panic_fill_line(PANIC_HEADER_ATTR);
    }

    panic_puts("  ", PANIC_BORDER_ATTR);
    for (int i = 0; i < 76; i++) panic_putc(0xCD, PANIC_BORDER_ATTR);
    panic_fill_line(PANIC_BORDER_ATTR);

    panic_puts("  System halted. Press reset to restart.", PANIC_DIM_ATTR);
    panic_fill_line(PANIC_HEADER_ATTR);

    serial_str("\r\n\033[91;1m");
    serial_str("════════════════════════════════════════════════════════════\r\n");
    serial_str("  KERNEL PANIC\r\n");
    serial_str("════════════════════════════════════════════════════════════\r\n");
    serial_str("\033[0m\033[97;41m  ");

    kvprintf(fmt, args);

    serial_str("\033[0m\r\n");

    if (file) {
        serial_str("\033[90m  at ");
        serial_str(file);
        serial_str(":");
        {
            char lbuf[12]; int lp = 0;
            int tmp = line;
            if (tmp == 0) { lbuf[lp++] = '0'; }
            else {
                char rev[12]; int rp = 0;
                while (tmp > 0) { rev[rp++] = '0' + (tmp % 10); tmp /= 10; }
                while (rp > 0) lbuf[lp++] = rev[--rp];
            }
            lbuf[lp] = '\0';
            serial_str(lbuf);
        }
        serial_str("\033[0m\r\n");
    }

    serial_str("\033[93m── Registers ──\033[0m\r\n");
    serial_str("  RAX=0x"); serial_hex(regs.rax, 16);
    serial_str("  RBX=0x"); serial_hex(regs.rbx, 16);
    serial_str("\r\n");
    serial_str("  RCX=0x"); serial_hex(regs.rcx, 16);
    serial_str("  RDX=0x"); serial_hex(regs.rdx, 16);
    serial_str("\r\n");
    serial_str("  RSI=0x"); serial_hex(regs.rsi, 16);
    serial_str("  RDI=0x"); serial_hex(regs.rdi, 16);
    serial_str("\r\n");
    serial_str("  RBP=0x"); serial_hex(regs.rbp, 16);
    serial_str("  RSP=0x"); serial_hex(regs.rsp, 16);
    serial_str("\r\n");
    serial_str("  RIP=0x"); serial_hex(regs.rip, 16);
    serial_str("  FLG=0x"); serial_hex(regs.rflags, 16);
    serial_str("\r\n");
    serial_str("  R8 =0x"); serial_hex(regs.r8, 16);
    serial_str("  R9 =0x"); serial_hex(regs.r9, 16);
    serial_str("\r\n");
    serial_str("  R10=0x"); serial_hex(regs.r10, 16);
    serial_str("  R11=0x"); serial_hex(regs.r11, 16);
    serial_str("\r\n");
    serial_str("  R12=0x"); serial_hex(regs.r12, 16);
    serial_str("  R13=0x"); serial_hex(regs.r13, 16);
    serial_str("\r\n");
    serial_str("  R14=0x"); serial_hex(regs.r14, 16);
    serial_str("  R15=0x"); serial_hex(regs.r15, 16);
    serial_str("\r\n");

    serial_str("\033[93m── Control Registers ──\033[0m\r\n");
    serial_str("  CR0=0x"); serial_hex(regs.cr0, 16);
    serial_str("  CR2=0x"); serial_hex(regs.cr2, 16);
    serial_str("\r\n");
    serial_str("  CR3=0x"); serial_hex(regs.cr3, 16);
    serial_str("  CR4=0x"); serial_hex(regs.cr4, 16);
    serial_str("\r\n");

    serial_str("\033[93m── Stack Trace ──\033[0m\r\n");
    rbp = (uint64_t *)regs.rbp;
    for (int frame = 0; frame < 16; frame++) {
        if ((uint64_t)rbp < 0xFFFF800000000000ULL) break;
        if ((uint64_t)rbp == 0) break;

        uint64_t ret_addr = rbp[1];
        if (ret_addr == 0) break;

        serial_str("  #");
        uart_putchar('0' + (frame / 10));
        uart_putchar('0' + (frame % 10));
        serial_str("  0x");
        serial_hex(ret_addr, 16);
        serial_str("\r\n");

        rbp = (uint64_t *)rbp[0];
    }

    serial_str("\033[91;1m");
    serial_str("════════════════════════════════════════════════════════════\r\n");
    serial_str("  System halted.\r\n");
    serial_str("════════════════════════════════════════════════════════════\r\n");
    serial_str("\033[0m");

    for (;;) {
        __asm__ volatile ("hlt");
    }
}

void kpanic(const char *fmt, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, fmt);
    kpanic_impl((const char *)0, 0, fmt, args);

    __builtin_unreachable();
}

void kpanic_at(const char *file, int line, const char *fmt, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, fmt);
    kpanic_impl(file, line, fmt, args);

    __builtin_unreachable();
}
