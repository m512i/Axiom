#include <uart.h>
#include <types.h>

#define UART_DATA       0
#define UART_IER        1
#define UART_FCR        2
#define UART_IIR        2
#define UART_LCR        3
#define UART_MCR        4
#define UART_LSR        5
#define UART_MSR        6
#define UART_SCRATCH    7

#define UART_DLL        0
#define UART_DLH        1

#define LSR_DATA_READY  (1 << 0)
#define LSR_THR_EMPTY   (1 << 5)
#define LSR_TEMT        (1 << 6)

#define LCR_DLAB        (1 << 7)
#define LCR_8N1         0x03

#define FCR_ENABLE      (1 << 0)
#define FCR_CLEAR_RX    (1 << 1)
#define FCR_CLEAR_TX    (1 << 2)
#define FCR_TRIGGER_14  0xC0

#define MCR_DTR         (1 << 0)
#define MCR_RTS         (1 << 1)
#define MCR_OUT1        (1 << 2)
#define MCR_OUT2        (1 << 3)
#define MCR_LOOP        (1 << 4)

#define DEFAULT_PORT    0x3F8

#define BAUD_115200     1
#define BAUD_57600      2
#define BAUD_38400      3
#define BAUD_9600       12

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t val;
    __asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

static uint16_t serial_port = DEFAULT_PORT;
static int serial_initialized = 0;

int uart_init(uint16_t port, uint32_t baud_rate)
{
    serial_port = port;

    uint16_t divisor;
    switch (baud_rate) {
        case 115200: divisor = BAUD_115200; break;
        case 57600:  divisor = BAUD_57600;  break;
        case 38400:  divisor = BAUD_38400;  break;
        case 9600:   divisor = BAUD_9600;   break;
        default:     divisor = BAUD_115200; break;
    }

    outb(port + UART_IER, 0x00);

    outb(port + UART_LCR, LCR_DLAB);

    outb(port + UART_DLL, (uint8_t)(divisor & 0xFF));
    outb(port + UART_DLH, (uint8_t)((divisor >> 8) & 0xFF));

    outb(port + UART_LCR, LCR_8N1);

    outb(port + UART_FCR, FCR_ENABLE | FCR_CLEAR_RX | FCR_CLEAR_TX | FCR_TRIGGER_14);

    outb(port + UART_MCR, MCR_DTR | MCR_RTS | MCR_OUT2);

    outb(port + UART_MCR, MCR_LOOP | MCR_DTR | MCR_RTS | MCR_OUT1 | MCR_OUT2);
    outb(port + UART_DATA, 0xAE);

    if (inb(port + UART_DATA) != 0xAE) {
        return -1;
    }

    outb(port + UART_MCR, MCR_DTR | MCR_RTS | MCR_OUT1 | MCR_OUT2);

    serial_initialized = 1;
    return 0;
}

static int uart_is_transmit_empty(void)
{
    return inb(serial_port + UART_LSR) & LSR_THR_EMPTY;
}

void uart_putchar(char c)
{
    if (!serial_initialized) return;

    while (!uart_is_transmit_empty()) {
        __asm__ volatile ("pause");
    }

    outb(serial_port + UART_DATA, (uint8_t)c);
}

void uart_write(const char *str)
{
    while (*str) {
        if (*str == '\n') {
            uart_putchar('\r');
        }
        uart_putchar(*str++);
    }
}

char uart_read(void)
{
    while (!(inb(serial_port + UART_LSR) & LSR_DATA_READY)) {
        __asm__ volatile ("pause");
    }
    return (char)inb(serial_port + UART_DATA);
}

int uart_read_nonblocking(void)
{
    if (inb(serial_port + UART_LSR) & LSR_DATA_READY) {
        return (int)inb(serial_port + UART_DATA);
    }
    return -1;
}

void uart_write_hex(uint64_t value)
{
    static const char hex[] = "0123456789ABCDEF";
    uart_write("0x");
    for (int i = 60; i >= 0; i -= 4) {
        uart_putchar(hex[(value >> i) & 0xF]);
    }
}
