#ifndef _AXIOM_USER_STDLIB_H
#define _AXIOM_USER_STDLIB_H

#include <axiom.h>

void    exit(int code);
int     atoi(const char *s);
long    atol(const char *s);
void   *malloc(size_t size);
void    free(void *ptr);
void   *realloc(void *ptr, size_t size);

#endif
