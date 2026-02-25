#include <printf.h>
#include <types.h>

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t kprintf_lock = 0;

extern void vga_putchar(char c);
extern void uart_putchar(char c);

static void (*putchar_fn)(char c) = (void *)0;
static void (*serial_fn)(char c) = (void *)0;

extern int log_serial_only;

static void kputchar(char c)
{
    if (putchar_fn && !log_serial_only) putchar_fn(c);
    if (serial_fn)  serial_fn(c);
}

static void print_string(const char *s)
{
    if (!s) s = "(null)";
    while (*s) {
        kputchar(*s++);
    }
}

static void print_unsigned(uint64_t value, int base, int uppercase,
                            int width, char pad_char)
{
    static const char digits_lower[] = "0123456789abcdef";
    static const char digits_upper[] = "0123456789ABCDEF";
    const char *digits = uppercase ? digits_upper : digits_lower;

    char buf[64];
    int pos = 0;

    if (value == 0) {
        buf[pos++] = '0';
    } else {
        while (value > 0) {
            buf[pos++] = digits[value % base];
            value /= base;
        }
    }

    while (pos < width) {
        buf[pos++] = pad_char;
    }

    while (pos > 0) {
        kputchar(buf[--pos]);
    }
}

static void print_signed(int64_t value, int width, char pad_char)
{
    if (value < 0) {
        kputchar('-');
        if (width > 0) width--;
        print_unsigned((uint64_t)(-value), 10, 0, width, pad_char);
    } else {
        print_unsigned((uint64_t)value, 10, 0, width, pad_char);
    }
}

void kvprintf(const char *fmt, __builtin_va_list args)
{
    while (*fmt) {
        if (*fmt != '%') {
            kputchar(*fmt++);
            continue;
        }

        fmt++;

        char pad_char = ' ';
        if (*fmt == '0') {
            pad_char = '0';
            fmt++;
        }

        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }

        int is_long = 0;
        if (*fmt == 'l') {
            is_long = 1;
            fmt++;
            if (*fmt == 'l') {
                fmt++;
            }
        }

        switch (*fmt) {
            case 'd':
            case 'i': {
                int64_t val;
                if (is_long) {
                    val = __builtin_va_arg(args, int64_t);
                } else {
                    val = __builtin_va_arg(args, int);
                }
                print_signed(val, width, pad_char);
                break;
            }

            case 'u': {
                uint64_t val;
                if (is_long) {
                    val = __builtin_va_arg(args, uint64_t);
                } else {
                    val = __builtin_va_arg(args, unsigned int);
                }
                print_unsigned(val, 10, 0, width, pad_char);
                break;
            }

            case 'x': {
                uint64_t val;
                if (is_long) {
                    val = __builtin_va_arg(args, uint64_t);
                } else {
                    val = __builtin_va_arg(args, unsigned int);
                }
                print_unsigned(val, 16, 0, width, pad_char);
                break;
            }

            case 'X': {
                uint64_t val;
                if (is_long) {
                    val = __builtin_va_arg(args, uint64_t);
                } else {
                    val = __builtin_va_arg(args, unsigned int);
                }
                print_unsigned(val, 16, 1, width, pad_char);
                break;
            }

            case 'p': {
                uint64_t val = (uint64_t)__builtin_va_arg(args, void *);
                print_string("0x");
                print_unsigned(val, 16, 0, 16, '0');
                break;
            }

            case 's': {
                const char *s = __builtin_va_arg(args, const char *);
                print_string(s);
                break;
            }

            case 'c': {
                char c = (char)__builtin_va_arg(args, int);
                kputchar(c);
                break;
            }

            case '%':
                kputchar('%');
                break;

            case '\0':
                return;

            default:
                kputchar('%');
                kputchar(*fmt);
                break;
        }

        fmt++;
    }
}

void kprintf(const char *fmt, ...)
{
    spinlock_acquire(&kprintf_lock);
    __builtin_va_list args;
    __builtin_va_start(args, fmt);
    kvprintf(fmt, args);
    __builtin_va_end(args);
    spinlock_release(&kprintf_lock);
}

void kprintf_init(void (*vga_fn)(char), void (*uart_fn)(char))
{
    putchar_fn = vga_fn;
    serial_fn  = uart_fn;
}

struct sprintf_ctx {
    char    *buf;
    uint64_t pos;
};

static void ksprintf_unsigned(struct sprintf_ctx *ctx, uint64_t value,
                               int base, int uppercase, int width, char pad)
{
    static const char lo[] = "0123456789abcdef";
    static const char hi[] = "0123456789ABCDEF";
    const char *digits = uppercase ? hi : lo;
    char tmp[64];
    int n = 0;
    if (value == 0) { tmp[n++] = '0'; }
    else { while (value) { tmp[n++] = digits[value % base]; value /= base; } }
    while (n < width) tmp[n++] = pad;
    while (n > 0) ctx->buf[ctx->pos++] = tmp[--n];
}

static void ksprintf_signed(struct sprintf_ctx *ctx, int64_t value,
                              int width, char pad)
{
    if (value < 0) {
        ctx->buf[ctx->pos++] = '-';
        if (width > 0) width--;
        ksprintf_unsigned(ctx, (uint64_t)(-value), 10, 0, width, pad);
    } else {
        ksprintf_unsigned(ctx, (uint64_t)value, 10, 0, width, pad);
    }
}

int ksprintf(char *buf, const char *fmt, ...)
{
    struct sprintf_ctx ctx = { .buf = buf, .pos = 0 };

    __builtin_va_list args;
    __builtin_va_start(args, fmt);

    while (*fmt) {
        if (*fmt != '%') { ctx.buf[ctx.pos++] = *fmt++; continue; }
        fmt++;

        char pad_char = ' ';
        if (*fmt == '0') { pad_char = '0'; fmt++; }

        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }

        int is_long = 0;
        if (*fmt == 'l') { is_long = 1; fmt++; if (*fmt == 'l') fmt++; }

        switch (*fmt) {
            case 'd': case 'i': {
                int64_t v = is_long ? __builtin_va_arg(args, int64_t)
                                    : __builtin_va_arg(args, int);
                ksprintf_signed(&ctx, v, width, pad_char);
                break;
            }
            case 'u': {
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                ksprintf_unsigned(&ctx, v, 10, 0, width, pad_char);
                break;
            }
            case 'x': {
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                ksprintf_unsigned(&ctx, v, 16, 0, width, pad_char);
                break;
            }
            case 'X': {
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                ksprintf_unsigned(&ctx, v, 16, 1, width, pad_char);
                break;
            }
            case 'p': {
                uint64_t v = (uint64_t)__builtin_va_arg(args, void *);
                ctx.buf[ctx.pos++] = '0'; ctx.buf[ctx.pos++] = 'x';
                ksprintf_unsigned(&ctx, v, 16, 0, 16, '0');
                break;
            }
            case 's': {
                const char *s = __builtin_va_arg(args, const char *);
                if (!s) s = "(null)";
                while (*s) ctx.buf[ctx.pos++] = *s++;
                break;
            }
            case 'c':
                ctx.buf[ctx.pos++] = (char)__builtin_va_arg(args, int);
                break;
            case '%':
                ctx.buf[ctx.pos++] = '%';
                break;
            case '\0':
                __builtin_va_end(args);
                ctx.buf[ctx.pos] = '\0';
                return (int)ctx.pos;
            default:
                ctx.buf[ctx.pos++] = '%';
                ctx.buf[ctx.pos++] = *fmt;
                break;
        }
        fmt++;
    }

    __builtin_va_end(args);
    ctx.buf[ctx.pos] = '\0';
    return (int)ctx.pos;
}
