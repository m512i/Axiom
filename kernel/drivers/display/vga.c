#include <types.h>

#define VGA_WIDTH       80
#define VGA_HEIGHT      25
#define VGA_BUFFER      0xFFFFFFFF800B8000ULL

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

static uint16_t *vga_buffer = (uint16_t *)VGA_BUFFER;
static uint8_t vga_color = 0;
static int vga_col = 0;
static int vga_row = 0;

#define SCROLLBACK_LINES    200
static uint16_t scrollback[SCROLLBACK_LINES][VGA_WIDTH];
static int sb_head = 0;
static int sb_count = 0;
static int sb_offset = 0;

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t vga_make_color(uint8_t fg, uint8_t bg)
{
    return fg | (bg << 4);
}

static inline uint16_t vga_make_entry(char c, uint8_t color)
{
    return (uint16_t)c | ((uint16_t)color << 8);
}

static void vga_update_cursor(void)
{
    uint16_t pos = (uint16_t)(vga_row * VGA_WIDTH + vga_col);

    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

static void vga_scroll(void)
{

    for (int i = 0; i < VGA_WIDTH; i++) {
        scrollback[sb_head][i] = vga_buffer[i];
    }
    sb_head = (sb_head + 1) % SCROLLBACK_LINES;
    if (sb_count < SCROLLBACK_LINES) sb_count++;

    for (int i = 0; i < (VGA_HEIGHT - 1) * VGA_WIDTH; i++) {
        vga_buffer[i] = vga_buffer[i + VGA_WIDTH];
    }

    uint16_t blank = vga_make_entry(' ', vga_color);
    for (int i = (VGA_HEIGHT - 1) * VGA_WIDTH; i < VGA_HEIGHT * VGA_WIDTH; i++) {
        vga_buffer[i] = blank;
    }

    vga_row = VGA_HEIGHT - 1;
}

void vga_putchar(char c)
{
    if (c == '\n') {
        vga_col = 0;
        vga_row++;
    } else if (c == '\r') {
        vga_col = 0;
    } else if (c == '\t') {
        vga_col = (vga_col + 8) & ~7;
    } else if (c == '\f') {
        extern void vga_clear(void);
        vga_clear();
        return;
    } else if (c == '\b') {
        if (vga_col > 0) {
            vga_col--;
            vga_buffer[vga_row * VGA_WIDTH + vga_col] =
                vga_make_entry(' ', vga_color);
        }
    } else {
        vga_buffer[vga_row * VGA_WIDTH + vga_col] =
            vga_make_entry(c, vga_color);
        vga_col++;
    }

    if (vga_col >= VGA_WIDTH) {
        vga_col = 0;
        vga_row++;
    }

    if (vga_row >= VGA_HEIGHT) {
        vga_scroll();
    }

    vga_update_cursor();
}

void vga_write(const char *str)
{
    while (*str) {
        vga_putchar(*str++);
    }
}

void vga_clear(void)
{
    uint16_t blank = vga_make_entry(' ', vga_color);
    for (int i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        vga_buffer[i] = blank;
    }
    vga_col = 0;
    vga_row = 0;
    vga_update_cursor();
}

void vga_set_color(uint8_t fg, uint8_t bg)
{
    vga_color = vga_make_color(fg, bg);
}

void vga_init(void)
{
    vga_buffer = (uint16_t *)VGA_BUFFER;
    vga_color = vga_make_color(VGA_LIGHT_GREY, VGA_BLACK);
    vga_col = 0;
    vga_row = 0;
    sb_head = 0;
    sb_count = 0;
    sb_offset = 0;
    vga_clear();
}

void vga_scrollback_up(int lines)
{
    sb_offset += lines;
    if (sb_offset > sb_count) sb_offset = sb_count;

    for (int row = 0; row < VGA_HEIGHT; row++) {
        int sb_line = sb_offset - (VGA_HEIGHT - row);
        if (sb_line >= 0 && sb_line < sb_count) {
            int idx = (sb_head - sb_count + sb_line + SCROLLBACK_LINES) % SCROLLBACK_LINES;
            for (int col = 0; col < VGA_WIDTH; col++) {
                vga_buffer[row * VGA_WIDTH + col] = scrollback[idx][col];
            }
        }
    }
    vga_update_cursor();
}

void vga_scrollback_down(int lines)
{
    sb_offset -= lines;
    if (sb_offset < 0) sb_offset = 0;

    if (sb_offset == 0) {

        return;
    }

    vga_scrollback_up(0);
}

int vga_scrollback_count(void)
{
    return sb_count;
}
