# Axiom OS - System Call Interface (Future)

## Overview

System calls will be implemented using the `SYSCALL`/`SYSRET` instruction pair
on x86_64, configured via MSRs (STAR, LSTAR, SFMASK).

## Planned System Calls

| Number | Name | Description |
|--------|------|-------------|
| 0 | `sys_read` | Read from a file descriptor |
| 1 | `sys_write` | Write to a file descriptor |
| 2 | `sys_open` | Open a file |
| 3 | `sys_close` | Close a file descriptor |
| 4 | `sys_stat` | Get file status |
| 5 | `sys_seek` | Reposition file offset |
| 6 | `sys_mmap` | Map memory |
| 7 | `sys_munmap` | Unmap memory |
| 8 | `sys_brk` | Change data segment size |
| 9 | `sys_exit` | Terminate process |
| 11 | `sys_exec` | Execute program |
| 12 | `sys_wait` | Wait for child process |
| 13 | `sys_getpid` | Get process ID |
| 14 | `sys_yield` | Yield CPU |
| 15 | `sys_sleep` | Sleep for N milliseconds |

## Calling Convention

```
Syscall Number: RAX
Arguments:      RDI, RSI, RDX, R10, R8, R9
Return Value:   RAX (negative = error)
Clobbered:      RCX, R11 (by SYSCALL instruction)
```

## MSR Configuration

```
MSR_STAR   = (kernel_cs << 32) | (user_cs << 48)
MSR_LSTAR  = address of syscall_entry
MSR_SFMASK = RFLAGS bits to clear on SYSCALL (IF, DF, TF)
```
