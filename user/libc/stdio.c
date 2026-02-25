#include <stdio.h>
#include <string.h>
#include <syscall.h>

int putchar(int c)
{
    char ch = (char)c;
    syscall3(SYS_WRITE, STDOUT_FILENO, (int64_t)&ch, 1);
    return c;
}

int puts(const char *s)
{
    size_t len = strlen(s);
    syscall3(SYS_WRITE, STDOUT_FILENO, (int64_t)s, (int64_t)len);
    putchar('\n');
    return 0;
}

int fputs(const char *s, int fd)
{
    size_t len = strlen(s);
    return (int)syscall3(SYS_WRITE, fd, (int64_t)s, (int64_t)len);
}

static void print_str(const char *s)
{
    syscall3(SYS_WRITE, STDOUT_FILENO, (int64_t)s, (int64_t)strlen(s));
}

static void print_unsigned(uint64_t val, int base, int uppercase, int width, char pad)
{
    static const char lo[] = "0123456789abcdef";
    static const char hi[] = "0123456789ABCDEF";
    const char *digits = uppercase ? hi : lo;
    char buf[64];
    int n = 0;

    if (val == 0) { buf[n++] = '0'; }
    else { while (val) { buf[n++] = digits[val % base]; val /= base; } }
    while (n < width) buf[n++] = pad;

    char out[64];
    for (int i = 0; i < n; i++) out[i] = buf[n - 1 - i];
    syscall3(SYS_WRITE, STDOUT_FILENO, (int64_t)out, n);
}

static void print_signed(int64_t val, int width, char pad)
{
    if (val < 0) {
        putchar('-');
        if (width > 0) width--;
        print_unsigned((uint64_t)(-val), 10, 0, width, pad);
    } else {
        print_unsigned((uint64_t)val, 10, 0, width, pad);
    }
}

int printf(const char *fmt, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, fmt);

    while (*fmt) {
        if (*fmt != '%') { putchar(*fmt++); continue; }
        fmt++;

        int left_align = 0;
        if (*fmt == '-') { left_align = 1; fmt++; }

        char pad_char = ' ';
        if (*fmt == '0' && !left_align) { pad_char = '0'; fmt++; }

        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }

        int is_long = 0;
        if (*fmt == 'l') { is_long = 1; fmt++; if (*fmt == 'l') fmt++; }

        switch (*fmt) {
            case 'd': case 'i': {
                int64_t v = is_long ? __builtin_va_arg(args, int64_t)
                                    : __builtin_va_arg(args, int);
                print_signed(v, width, pad_char);
                break;
            }
            case 'u': {
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                print_unsigned(v, 10, 0, width, pad_char);
                break;
            }
            case 'x': {
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                print_unsigned(v, 16, 0, width, pad_char);
                break;
            }
            case 'X': {
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                print_unsigned(v, 16, 1, width, pad_char);
                break;
            }
            case 'p': {
                uint64_t v = (uint64_t)__builtin_va_arg(args, void *);
                print_str("0x");
                print_unsigned(v, 16, 0, 16, '0');
                break;
            }
            case 's': {
                const char *s = __builtin_va_arg(args, const char *);
                if (!s) s = "(null)";
                int slen = 0;
                while (s[slen]) slen++;
                if (!left_align) {
                    for (int i = slen; i < width; i++) putchar(' ');
                }
                print_str(s);
                if (left_align) {
                    for (int i = slen; i < width; i++) putchar(' ');
                }
                break;
            }
            case 'c':
                putchar(__builtin_va_arg(args, int));
                break;
            case '%':
                putchar('%');
                break;
            default:
                putchar('%');
                putchar(*fmt);
                break;
        }
        fmt++;
    }

    __builtin_va_end(args);
    return 0;
}

int sprintf(char *buf, const char *fmt, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, fmt);

    int pos = 0;

    while (*fmt) {
        if (*fmt != '%') { buf[pos++] = *fmt++; continue; }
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
                if (v < 0) { buf[pos++] = '-'; v = -v; if (width > 0) width--; }
                char tmp[24]; int n = 0;
                uint64_t uv = (uint64_t)v;
                if (uv == 0) tmp[n++] = '0';
                else while (uv) { tmp[n++] = '0' + uv % 10; uv /= 10; }
                while (n < width) tmp[n++] = pad_char;
                for (int i = n - 1; i >= 0; i--) buf[pos++] = tmp[i];
                break;
            }
            case 'u': {
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                char tmp[24]; int n = 0;
                if (v == 0) tmp[n++] = '0';
                else while (v) { tmp[n++] = '0' + v % 10; v /= 10; }
                while (n < width) tmp[n++] = pad_char;
                for (int i = n - 1; i >= 0; i--) buf[pos++] = tmp[i];
                break;
            }
            case 'x': case 'X': {
                const char *hex = (*fmt == 'X') ? "0123456789ABCDEF" : "0123456789abcdef";
                uint64_t v = is_long ? __builtin_va_arg(args, uint64_t)
                                     : __builtin_va_arg(args, unsigned int);
                char tmp[24]; int n = 0;
                if (v == 0) tmp[n++] = '0';
                else while (v) { tmp[n++] = hex[v % 16]; v /= 16; }
                while (n < width) tmp[n++] = pad_char;
                for (int i = n - 1; i >= 0; i--) buf[pos++] = tmp[i];
                break;
            }
            case 's': {
                const char *s = __builtin_va_arg(args, const char *);
                if (!s) s = "(null)";
                while (*s) buf[pos++] = *s++;
                break;
            }
            case 'c':
                buf[pos++] = (char)__builtin_va_arg(args, int);
                break;
            case '%':
                buf[pos++] = '%';
                break;
            default:
                buf[pos++] = '%';
                buf[pos++] = *fmt;
                break;
        }
        fmt++;
    }

    __builtin_va_end(args);
    buf[pos] = '\0';
    return pos;
}

char *gets(char *buf, int size)
{
    int i = 0;
    while (i < size - 1) {
        char c;
        ssize_t n = syscall3(SYS_READ, STDIN_FILENO, (int64_t)&c, 1);
        if (n <= 0) {
            if (i == 0) return NULL;
            break;
        }
        if (c == '\n' || c == '\r') break;
        if (c == '\b' || c == 127) {
            if (i > 0) i--;
            continue;
        }
        buf[i++] = c;
    }
    buf[i] = '\0';
    return buf;
}
