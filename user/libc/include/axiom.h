/*
 * definitions shared by all userspace headers or something
 * The actual syscall wrappers and library functions are in separate files:
 *   <syscall.h>  - Raw syscall interface
 *   <unistd.h>   - POSIX-like wrappers (read, write, open, spawn, etc.)
 *   <stdio.h>    - printf, puts, gets
 *   <stdlib.h>   - exit, malloc, free, atoi
 *   <string.h>   - strlen, strcmp, memcpy, memset, etc.
 */

#ifndef _AXIOM_H
#define _AXIOM_H

typedef unsigned long      uint64_t;
typedef long               int64_t;
typedef unsigned int       uint32_t;
typedef int                int32_t;
typedef unsigned short     uint16_t;
typedef short              int16_t;
typedef unsigned char      uint8_t;
typedef signed char        int8_t;
typedef uint64_t           size_t;
typedef int64_t            ssize_t;

#define NULL ((void *)0)

#define O_RDONLY    0x0000
#define O_WRONLY    0x0001
#define O_RDWR      0x0002
#define O_CREAT     0x0040
#define O_TRUNC     0x0200
#define O_APPEND    0x0400

#define SEEK_SET    0
#define SEEK_CUR    1
#define SEEK_END    2

#define PROT_READ   (1 << 0)
#define PROT_WRITE  (1 << 1)
#define PROT_EXEC   (1 << 2)
#define MAP_FAILED  ((void *)(uint64_t)-1)

#endif