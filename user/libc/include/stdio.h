
#ifndef _AXIOM_USER_STDIO_H
#define _AXIOM_USER_STDIO_H

#include <axiom.h>

#define STDIN_FILENO    0
#define STDOUT_FILENO   1
#define STDERR_FILENO   2

#define EOF             (-1)

int     putchar(int c);
int     puts(const char *s);
int     printf(const char *fmt, ...);
int     sprintf(char *buf, const char *fmt, ...);
int     fputs(const char *s, int fd);
char   *gets(char *buf, int size);

#endif
