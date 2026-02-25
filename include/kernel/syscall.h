#ifndef _AXIOM_SYSCALL_H
#define _AXIOM_SYSCALL_H

#include <types.h>

#define SYS_READ        0
#define SYS_WRITE       1
#define SYS_OPEN        2
#define SYS_CLOSE       3
#define SYS_STAT        4
#define SYS_SEEK        5
#define SYS_MMAP        9
#define SYS_MUNMAP      11
#define SYS_BRK         12
#define SYS_YIELD       24
#define SYS_GETPID      39
#define SYS_SPAWN       57
#define SYS_EXEC        59
#define SYS_EXIT        60
#define SYS_WAITPID     61
#define SYS_READDIR     78
#define SYS_GETCWD      79
#define SYS_CHDIR       80
#define SYS_MKDIR       83
#define SYS_UNLINK      87
#define SYS_RMDIR       84
#define SYS_RENAME      82
#define SYS_FSYNC       74
#define SYS_SYNC        162
#define SYS_IOCTL       16
#define SYS_DEBUG       255    /* Debug print (temporary) */

#define SYSCALL_MAX     256

typedef int64_t (*syscall_fn)(int64_t arg1, int64_t arg2, int64_t arg3,
                               int64_t arg4, int64_t arg5);

void syscall_init(void);
extern void syscall_entry(void);
extern void return_to_usermode(uint64_t rip, uint64_t rsp);
extern uint64_t syscall_kernel_rsp;

#endif
