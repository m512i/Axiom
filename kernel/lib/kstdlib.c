#include <types.h>

int kabs(int n)
{
    return (n < 0) ? -n : n;
}

int64_t klabs(int64_t n)
{
    return (n < 0) ? -n : n;
}

uint64_t kmin(uint64_t a, uint64_t b)
{
    return (a < b) ? a : b;
}

uint64_t kmax(uint64_t a, uint64_t b)
{
    return (a > b) ? a : b;
}

uint64_t kclamp(uint64_t val, uint64_t min_val, uint64_t max_val)
{
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

uint64_t align_up(uint64_t value, uint64_t alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

uint64_t align_down(uint64_t value, uint64_t alignment)
{
    return value & ~(alignment - 1);
}

int is_aligned(uint64_t value, uint64_t alignment)
{
    return (value & (alignment - 1)) == 0;
}

int is_power_of_2(uint64_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

uint32_t klog2(uint64_t value)
{
    if (value == 0) return 0;

    uint32_t result = 0;
    while (value >>= 1) {
        result++;
    }
    return result;
}

uint64_t div_round_up(uint64_t numerator, uint64_t denominator)
{
    if (denominator == 0) return 0;
    return (numerator + denominator - 1) / denominator;
}

int katoi(const char *s)
{
    int result = 0;
    int sign = 1;

    while (*s == ' ' || *s == '\t') s++;

    if (*s == '-') {
        sign = -1;
        s++;
    } else if (*s == '+') {
        s++;
    }

    while (*s >= '0' && *s <= '9') {
        result = result * 10 + (*s - '0');
        s++;
    }

    return result * sign;
}

char *kitoa(int64_t value, char *buf, int base)
{
    static const char digits[] = "0123456789abcdef";
    char tmp[64];
    int pos = 0;
    int negative = 0;

    if (base < 2 || base > 16) {
        buf[0] = '\0';
        return buf;
    }

    if (value < 0 && base == 10) {
        negative = 1;
        value = -value;
    }

    uint64_t uval = (uint64_t)value;

    if (uval == 0) {
        tmp[pos++] = '0';
    } else {
        while (uval > 0) {
            tmp[pos++] = digits[uval % base];
            uval /= base;
        }
    }

    int i = 0;
    if (negative) buf[i++] = '-';

    while (pos > 0) {
        buf[i++] = tmp[--pos];
    }
    buf[i] = '\0';

    return buf;
}

void panic(const char *msg)
{
    extern void kprintf(const char *fmt, ...);

    kprintf("\n\n=== KERNEL PANIC ===\n");
    kprintf("%s\n", msg);
    kprintf("System halted.\n");

    __asm__ volatile ("cli");
    for (;;) {
        __asm__ volatile ("hlt");
    }
}
