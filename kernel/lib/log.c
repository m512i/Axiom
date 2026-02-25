#include <log.h>
#include <printf.h>
#include <types.h>

#define VGA_BLACK       0x0
#define VGA_BLUE        0x1
#define VGA_GREEN       0x2
#define VGA_CYAN        0x3
#define VGA_RED         0x4
#define VGA_MAGENTA     0x5
#define VGA_BROWN       0x6
#define VGA_LIGHT_GREY  0x7
#define VGA_DARK_GREY   0x8
#define VGA_LIGHT_BLUE  0x9
#define VGA_LIGHT_GREEN 0xA
#define VGA_LIGHT_CYAN  0xB
#define VGA_LIGHT_RED   0xC
#define VGA_PINK        0xD
#define VGA_YELLOW      0xE
#define VGA_WHITE       0xF

extern void vga_set_color(uint8_t fg, uint8_t bg);
extern void vga_putchar(char c);

extern void uart_putchar(char c);

static int runtime_log_level = LOG_LEVEL_DEBUG;

int log_serial_only = 0;

extern volatile uint64_t scheduler_ticks;

static void serial_str(const char *s)
{
    while (*s) uart_putchar(*s++);
}

static void serial_ansi_reset(void)
{
    serial_str("\033[0m");
}

static void serial_ansi_color(int level)
{
    switch (level) {
        case LOG_LEVEL_DEBUG: serial_str("\033[90m");         break;
        case LOG_LEVEL_INFO:  serial_str("\033[96m");         break;
        case LOG_LEVEL_OK:    serial_str("\033[92m");         break;
        case LOG_LEVEL_WARN:  serial_str("\033[93m");         break;
        case LOG_LEVEL_ERROR: serial_str("\033[91m");         break;
        case LOG_LEVEL_PANIC: serial_str("\033[97;41m");      break;
    }
}

static void serial_ansi_dim(void)
{
    serial_str("\033[90m");
}

static void serial_ansi_bold(void)
{
    serial_str("\033[1m");
}

static void vga_level_color(int level)
{
    switch (level) {
        case LOG_LEVEL_DEBUG: vga_set_color(VGA_DARK_GREY,   VGA_BLACK); break;
        case LOG_LEVEL_INFO:  vga_set_color(VGA_LIGHT_CYAN,  VGA_BLACK); break;
        case LOG_LEVEL_OK:    vga_set_color(VGA_LIGHT_GREEN, VGA_BLACK); break;
        case LOG_LEVEL_WARN:  vga_set_color(VGA_YELLOW,      VGA_BLACK); break;
        case LOG_LEVEL_ERROR: vga_set_color(VGA_LIGHT_RED,   VGA_BLACK); break;
        case LOG_LEVEL_PANIC: vga_set_color(VGA_WHITE,       VGA_RED);   break;
    }
}

static void vga_default_color(void)
{
    vga_set_color(VGA_LIGHT_GREY, VGA_BLACK);
}

static void vga_dim_color(void)
{
    vga_set_color(VGA_DARK_GREY, VGA_BLACK);
}

static void vga_subsys_color(void)
{
    vga_set_color(VGA_WHITE, VGA_BLACK);
}

static const char *level_tag(int level)
{
    switch (level) {
        case LOG_LEVEL_DEBUG: return " DBG";
        case LOG_LEVEL_INFO:  return "INFO";
        case LOG_LEVEL_OK:    return " OK ";
        case LOG_LEVEL_WARN:  return "WARN";
        case LOG_LEVEL_ERROR: return " ERR";
        case LOG_LEVEL_PANIC: return "!!!!";
        default:              return "????";
    }
}

static inline void log_vga_put(char c)
{
    if (!log_serial_only) vga_putchar(c);
}

static inline void log_vga_color(uint8_t fg, uint8_t bg)
{
    if (!log_serial_only) vga_set_color(fg, bg);
}

static void vga_str(const char *s)
{
    if (log_serial_only) return;
    while (*s) vga_putchar(*s++);
}

static void print_decimal(uint64_t val)
{
    char buf[20];
    int pos = 0;
    if (val == 0) {
        log_vga_put('0');
        uart_putchar('0');
        return;
    }
    while (val > 0) {
        buf[pos++] = '0' + (val % 10);
        val /= 10;
    }
    while (pos > 0) {
        pos--;
        log_vga_put(buf[pos]);
        uart_putchar(buf[pos]);
    }
}

static void print_padded(uint64_t val, int width)
{
    char buf[20];
    int pos = 0;
    if (val == 0) {
        for (int i = 0; i < width; i++) {
            log_vga_put('0');
            uart_putchar('0');
        }
        return;
    }
    while (val > 0) {
        buf[pos++] = '0' + (val % 10);
        val /= 10;
    }
    while (pos < width) {
        buf[pos++] = '0';
    }
    while (pos > 0) {
        pos--;
        log_vga_put(buf[pos]);
        uart_putchar(buf[pos]);
    }
}

static void print_subsys_padded(const char *sub, int width)
{
    int i = 0;
    while (sub[i] && i < width) {
        log_vga_put(sub[i]);
        uart_putchar(sub[i]);
        i++;
    }
    while (i < width) {
        log_vga_put(' ');
        uart_putchar(' ');
        i++;
    }
}

void klog(int level, const char *subsystem, const char *fmt, ...)
{
    if (level < runtime_log_level) return;

    uint64_t ticks = 0;

    ticks = scheduler_ticks;
    uint64_t secs = ticks / 100;
    uint64_t hundredths = ticks % 100;

    if (!log_serial_only) vga_dim_color();

    serial_ansi_dim();

    log_vga_put('[');
    uart_putchar('[');
    print_padded(secs, 4);
    log_vga_put('.');
    uart_putchar('.');
    print_padded(hundredths, 2);
    log_vga_put(']');
    uart_putchar(']');
    log_vga_put(' ');
    uart_putchar(' ');

    const char *tag = level_tag(level);

    if (!log_serial_only) vga_level_color(level);
    log_vga_put('[');
    vga_str(tag);
    log_vga_put(']');

    serial_ansi_color(level);
    serial_ansi_bold();
    uart_putchar('[');
    serial_str(tag);
    uart_putchar(']');
    serial_ansi_reset();

    log_vga_put(' ');
    uart_putchar(' ');

    if (!log_serial_only) vga_subsys_color();
    serial_ansi_bold();

    log_vga_put('[');
    uart_putchar('[');
    print_subsys_padded(subsystem, 5);
    log_vga_put(']');
    uart_putchar(']');

    serial_ansi_reset();

    log_vga_put(' ');
    uart_putchar(' ');

    switch (level) {
        case LOG_LEVEL_DEBUG: log_vga_color(VGA_DARK_GREY,   VGA_BLACK); break;
        case LOG_LEVEL_INFO:  log_vga_color(VGA_LIGHT_GREY,  VGA_BLACK); break;
        case LOG_LEVEL_OK:    log_vga_color(VGA_LIGHT_GREEN, VGA_BLACK); break;
        case LOG_LEVEL_WARN:  log_vga_color(VGA_YELLOW,      VGA_BLACK); break;
        case LOG_LEVEL_ERROR: log_vga_color(VGA_LIGHT_RED,   VGA_BLACK); break;
        case LOG_LEVEL_PANIC: log_vga_color(VGA_WHITE,       VGA_RED);   break;
        default:              log_vga_color(VGA_LIGHT_GREY,  VGA_BLACK); break;
    }

    serial_ansi_color(level);

    __builtin_va_list args;
    __builtin_va_start(args, fmt);
    kvprintf(fmt, args);
    __builtin_va_end(args);

    serial_ansi_reset();

    if (!log_serial_only) vga_default_color();
    log_vga_put('\n');
    uart_putchar('\r');
    uart_putchar('\n');
}

void log_set_level(int level)
{
    runtime_log_level = level;
}

int log_get_level(void)
{
    return runtime_log_level;
}
