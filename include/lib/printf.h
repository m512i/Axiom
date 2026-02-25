#ifndef _AXIOM_PRINTF_H
#define _AXIOM_PRINTF_H

#include <types.h>

void kprintf(const char *fmt, ...);
void kvprintf(const char *fmt, __builtin_va_list args);
void kprintf_init(void (*vga_fn)(char), void (*uart_fn)(char));
int  ksprintf(char *buf, const char *fmt, ...);

#endif 
