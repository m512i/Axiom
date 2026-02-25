#ifndef _AXIOM_KEYBOARD_H
#define _AXIOM_KEYBOARD_H

#include <types.h>

struct key_event {
    uint8_t  scancode;
    char     ascii;
    uint8_t  pressed;
    uint8_t  shift;
    uint8_t  ctrl;
    uint8_t  alt;
};

void kbd_init(void);
int  kbd_read_event(struct key_event *out);
char kbd_getchar(void);
char kbd_getchar_blocking(void);
int  kbd_has_data(void);

#endif
