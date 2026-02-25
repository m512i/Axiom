#ifndef _AXIOM_UART_H
#define _AXIOM_UART_H

#include <types.h>

#define COM1    0x3F8
#define COM2    0x2F8
#define COM3    0x3E8
#define COM4    0x2E8

int  uart_init(uint16_t port, uint32_t baud_rate);
void uart_putchar(char c);
void uart_write(const char *str);
char uart_read(void);
int  uart_read_nonblocking(void);
void uart_write_hex(uint64_t value);

#endif
