#include <types.h>
#include <printf.h>

#define KBD_DATA_PORT       0x60
#define KBD_STATUS_PORT     0x64
#define KBD_CMD_PORT        0x64

#define KBD_STATUS_OBF      0x01
#define KBD_STATUS_IBF      0x02

#define KBD_IRQ             1
#define KBD_VECTOR          33

#define KBD_BUFFER_SIZE     256

struct key_event {
    uint8_t  scancode;
    char     ascii;
    uint8_t  pressed;
    uint8_t  shift;
    uint8_t  ctrl;
    uint8_t  alt;
};

static struct key_event key_buffer[KBD_BUFFER_SIZE];
static volatile uint32_t kb_head = 0;
static volatile uint32_t kb_tail = 0;
static volatile uint32_t kb_count = 0;

static volatile uint8_t shift_held = 0;
static volatile uint8_t ctrl_held  = 0;
static volatile uint8_t alt_held   = 0;
static volatile uint8_t caps_lock  = 0;

extern void spinlock_acquire(volatile uint32_t *lock);
extern void spinlock_release(volatile uint32_t *lock);
static volatile uint32_t kbd_lock = 0;

extern void register_interrupt_handler(uint8_t vector, void *handler);
extern void ioapic_route_irq(uint8_t irq, uint8_t vector, uint8_t dest,
                              int level, int active_low);
extern void ioapic_unmask_irq(uint8_t irq);
extern void lapic_eoi(void);
extern uint32_t lapic_get_id(void);

static inline uint8_t inb(uint16_t port)
{
    uint8_t val;
    __asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static const char scancode_ascii[128] = {
    0,   27, '1', '2', '3', '4', '5', '6',
    '7', '8', '9', '0', '-', '=', '\b', '\t',
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',
    'o', 'p', '[', ']', '\n', 0,   'a', 's',
    'd', 'f', 'g', 'h', 'j', 'k', 'l', ';',
    '\'', '`', 0,  '\\', 'z', 'x', 'c', 'v',
    'b', 'n', 'm', ',', '.', '/', 0,   '*',
    0,   ' ', 0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   '7',
    '8', '9', '-', '4', '5', '6', '+', '1',
    '2', '3', '0', '.', 0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
};

static const char scancode_ascii_shift[128] = {
    0,   27, '!', '@', '#', '$', '%', '^',
    '&', '*', '(', ')', '_', '+', '\b', '\t',
    'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I',
    'O', 'P', '{', '}', '\n', 0,   'A', 'S',
    'D', 'F', 'G', 'H', 'J', 'K', 'L', ':',
    '"', '~', 0,   '|', 'Z', 'X', 'C', 'V',
    'B', 'N', 'M', '<', '>', '?', 0,   '*',
    0,   ' ', 0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,
};

#define SC_LSHIFT_PRESS     0x2A
#define SC_RSHIFT_PRESS     0x36
#define SC_LSHIFT_RELEASE   0xAA
#define SC_RSHIFT_RELEASE   0xB6
#define SC_LCTRL_PRESS      0x1D
#define SC_LCTRL_RELEASE    0x9D
#define SC_LALT_PRESS       0x38
#define SC_LALT_RELEASE     0xB8
#define SC_CAPSLOCK_PRESS   0x3A

static char kbd_translate(uint8_t scancode)
{
    if (scancode >= 128) return 0;

    char c;
    if (shift_held) {
        c = scancode_ascii_shift[scancode];
    } else {
        c = scancode_ascii[scancode];
    }

    if (caps_lock && c >= 'a' && c <= 'z') {
        c -= 32;
    } else if (caps_lock && c >= 'A' && c <= 'Z' && !shift_held) {

    } else if (caps_lock && shift_held && c >= 'A' && c <= 'Z') {
        c += 32;
    }

    if (ctrl_held && c >= 'a' && c <= 'z') {
        c = c - 'a' + 1;
    } else if (ctrl_held && c >= 'A' && c <= 'Z') {
        c = c - 'A' + 1;
    }

    return c;
}

static void kbd_buffer_push(uint8_t scancode, char ascii, uint8_t pressed)
{
    if (kb_count >= KBD_BUFFER_SIZE) return;

    struct key_event *ev = &key_buffer[kb_head];
    ev->scancode = scancode;
    ev->ascii    = ascii;
    ev->pressed  = pressed;
    ev->shift    = shift_held;
    ev->ctrl     = ctrl_held;
    ev->alt      = alt_held;

    kb_head = (kb_head + 1) % KBD_BUFFER_SIZE;
    kb_count++;
}

static void kbd_irq_handler(void *frame)
{
    (void)frame;

    uint8_t scancode = inb(KBD_DATA_PORT);

    switch (scancode) {
        case SC_LSHIFT_PRESS:
        case SC_RSHIFT_PRESS:
            shift_held = 1;
            lapic_eoi();
            return;
        case SC_LSHIFT_RELEASE:
        case SC_RSHIFT_RELEASE:
            shift_held = 0;
            lapic_eoi();
            return;
        case SC_LCTRL_PRESS:
            ctrl_held = 1;
            lapic_eoi();
            return;
        case SC_LCTRL_RELEASE:
            ctrl_held = 0;
            lapic_eoi();
            return;
        case SC_LALT_PRESS:
            alt_held = 1;
            lapic_eoi();
            return;
        case SC_LALT_RELEASE:
            alt_held = 0;
            lapic_eoi();
            return;
        case SC_CAPSLOCK_PRESS:
            caps_lock ^= 1;
            lapic_eoi();
            return;
        default:
            break;
    }

    uint8_t pressed = !(scancode & 0x80);
    uint8_t code = scancode & 0x7F;

    char ascii = 0;
    if (pressed) {
        ascii = kbd_translate(code);
    }

    spinlock_acquire(&kbd_lock);
    kbd_buffer_push(code, ascii, pressed);
    spinlock_release(&kbd_lock);

    lapic_eoi();
}

int kbd_read_event(struct key_event *out)
{
    spinlock_acquire(&kbd_lock);

    if (kb_count == 0) {
        spinlock_release(&kbd_lock);
        return 0;
    }

    *out = key_buffer[kb_tail];
    kb_tail = (kb_tail + 1) % KBD_BUFFER_SIZE;
    kb_count--;

    spinlock_release(&kbd_lock);
    return 1;
}

char kbd_getchar(void)
{
    struct key_event ev;
    while (kbd_read_event(&ev)) {
        if (ev.pressed && ev.ascii != 0) {
            return ev.ascii;
        }
    }
    return 0;
}

char kbd_getchar_blocking(void)
{
    while (1) {
        char c = kbd_getchar();
        if (c != 0) return c;
        __asm__ volatile ("hlt");
    }
}

int kbd_has_data(void)
{
    return kb_count > 0;
}

void kbd_init(void)
{

    while (inb(KBD_STATUS_PORT) & KBD_STATUS_OBF) {
        inb(KBD_DATA_PORT);
    }

    register_interrupt_handler(KBD_VECTOR, (void *)kbd_irq_handler);

    ioapic_route_irq(KBD_IRQ, KBD_VECTOR, 0, 0, 0);
    ioapic_unmask_irq(KBD_IRQ);

    kprintf("PS/2 Keyboard: Initialized (IRQ%d -> vector %d)\n",
            KBD_IRQ, KBD_VECTOR);
}
