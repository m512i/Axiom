#ifndef _AXIOM_STRING_H
#define _AXIOM_STRING_H

#include <types.h>

void    *memcpy(void *dest, const void *src, uint64_t n);
void    *memset(void *dest, int c, uint64_t n);
void    *memmove(void *dest, const void *src, uint64_t n);
int      memcmp(const void *s1, const void *s2, uint64_t n);
void    *memchr(const void *s, int c, uint64_t n);

uint64_t strlen(const char *s);
int      strcmp(const char *s1, const char *s2);
int      strncmp(const char *s1, const char *s2, uint64_t n);
char    *strcpy(char *dest, const char *src);
char    *strncpy(char *dest, const char *src, uint64_t n);
char    *strcat(char *dest, const char *src);
char    *strchr(const char *s, int c);
char    *strrchr(const char *s, int c);

void    *memcpy_fast(void *dest, const void *src, uint64_t n);
void    *memset_fast(void *dest, int c, uint64_t n);
int      memcmp_fast(const void *s1, const void *s2, uint64_t n);

#endif
