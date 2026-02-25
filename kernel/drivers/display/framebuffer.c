#include <types.h>
#include <string.h>

struct framebuffer {
    uint32_t *buffer;
    uint32_t  width;
    uint32_t  height;
    uint32_t  pitch;
    uint32_t  bpp;
    uint32_t  pixels_per_line;
};

static struct framebuffer fb;

static int fb_cursor_x = 0;
static int fb_cursor_y = 0;
static uint32_t fb_fg_color = 0xFFCCCCCC;
static uint32_t fb_bg_color = 0xFF000000;

#define FONT_WIDTH  8
#define FONT_HEIGHT 16

void fb_clear(uint32_t color);

void fb_init(uint64_t addr, uint32_t width, uint32_t height,
             uint32_t pitch, uint32_t bpp)
{
    fb.buffer = (uint32_t *)addr;
    fb.width  = width;
    fb.height = height;
    fb.pitch  = pitch;
    fb.bpp    = bpp;
    fb.pixels_per_line = pitch / (bpp / 8);

    fb_cursor_x = 0;
    fb_cursor_y = 0;

    fb_clear(fb_bg_color);
}

void fb_put_pixel(uint32_t x, uint32_t y, uint32_t color)
{
    if (x >= fb.width || y >= fb.height) return;
    fb.buffer[y * fb.pixels_per_line + x] = color;
}

uint32_t fb_get_pixel(uint32_t x, uint32_t y)
{
    if (x >= fb.width || y >= fb.height) return 0;
    return fb.buffer[y * fb.pixels_per_line + x];
}

void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color)
{
    for (uint32_t row = y; row < y + h && row < fb.height; row++) {
        for (uint32_t col = x; col < x + w && col < fb.width; col++) {
            fb.buffer[row * fb.pixels_per_line + col] = color;
        }
    }
}

void fb_clear(uint32_t color)
{
    for (uint32_t y = 0; y < fb.height; y++) {
        for (uint32_t x = 0; x < fb.width; x++) {
            fb.buffer[y * fb.pixels_per_line + x] = color;
        }
    }
}

static void fb_scroll(void)
{

    uint32_t line_bytes = fb.pitch;
    uint8_t *buf = (uint8_t *)fb.buffer;

    uint32_t copy_height = fb.height - FONT_HEIGHT;
    for (uint32_t y = 0; y < copy_height; y++) {
        memcpy(buf + y * line_bytes,
               buf + (y + FONT_HEIGHT) * line_bytes,
               line_bytes);
    }

    for (uint32_t y = copy_height; y < fb.height; y++) {
        for (uint32_t x = 0; x < fb.width; x++) {
            fb.buffer[y * fb.pixels_per_line + x] = fb_bg_color;
        }
    }
}

void fb_draw_char(uint32_t px, uint32_t py, char c, uint32_t fg, uint32_t bg)
{

    if (c < 32 || c > 126) c = '?';

    for (int row = 0; row < FONT_HEIGHT; row++) {
        for (int col = 0; col < FONT_WIDTH; col++) {

            uint32_t color = (c != ' ') ? fg : bg;
            fb_put_pixel(px + col, py + row, color);
        }
    }
}

void fb_putchar(char c)
{
    if (!fb.buffer) return;

    uint32_t max_cols = fb.width / FONT_WIDTH;
    uint32_t max_rows = fb.height / FONT_HEIGHT;

    if (c == '\n') {
        fb_cursor_x = 0;
        fb_cursor_y++;
    } else if (c == '\r') {
        fb_cursor_x = 0;
    } else if (c == '\t') {
        fb_cursor_x = (fb_cursor_x + 8) & ~7;
    } else {
        uint32_t px = fb_cursor_x * FONT_WIDTH;
        uint32_t py = fb_cursor_y * FONT_HEIGHT;
        fb_draw_char(px, py, c, fb_fg_color, fb_bg_color);
        fb_cursor_x++;
    }

    if ((uint32_t)fb_cursor_x >= max_cols) {
        fb_cursor_x = 0;
        fb_cursor_y++;
    }

    if ((uint32_t)fb_cursor_y >= max_rows) {
        fb_scroll();
        fb_cursor_y = max_rows - 1;
    }
}

void fb_write(const char *str)
{
    while (*str) {
        fb_putchar(*str++);
    }
}

void fb_set_color(uint32_t fg, uint32_t bg)
{
    fb_fg_color = fg;
    fb_bg_color = bg;
}

uint32_t fb_get_width(void)  { return fb.width; }
uint32_t fb_get_height(void) { return fb.height; }
uint32_t fb_get_pitch(void)  { return fb.pitch; }
uint32_t fb_get_bpp(void)    { return fb.bpp; }
