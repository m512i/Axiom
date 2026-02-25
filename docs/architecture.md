# Axiom OS - Architecture Documentation

## Overview

Axiom is a 64-bit freestanding operating system targeting x86_64 architecture.
It is built entirely from scratch without any standard library dependencies.

## Memory Layout

```
Virtual Address Space:
  0x0000000000000000 - 0x00007FFFFFFFFFFF  User space (future)
  0xFFFF800000000000 - 0xFFFFFFFF7FFFFFFF  Kernel heap / MMIO mappings
  0xFFFFFFFF80000000 - 0xFFFFFFFFFFFFFFFF  Kernel image (higher half)

Physical Memory:
  0x00000000 - 0x000FFFFF  Legacy region (BIOS, VGA, etc.)
  0x00100000 - ...         Kernel loaded here (1 MB)
  ...                      Free memory (managed by PMM)
```

## Boot Process

### BIOS Boot Path
1. **Stage 1** (`stage1.asm`): MBR at 0x7C00, loads Stage 2
2. **Stage 2** (`stage2.asm`): Enables A20, detects memory, loads kernel
3. **Long Mode Transition**: Sets up identity + higher-half paging, enters 64-bit
4. **Kernel Entry** (`entry.asm`): Sets up stack, clears BSS, calls `kernel_main`

### UEFI Boot Path
1. **UEFI Main** (`main.c`): Entry via EFI_MAIN
2. **Boot Services**: Load kernel ELF, get memory map, set up framebuffer
3. **Exit Boot Services**: Transition to OS control
4. **Kernel Entry**: Same as BIOS path from `kernel_main` onward

## Kernel Subsystems

### CPU Management
- **GDT**: Kernel/User code+data segments, TSS descriptor
- **IDT**: 256 interrupt vectors with ISR stubs
- **TSS**: RSP0 for privilege transitions, IST entries
- **CPUID**: Feature detection and caching
- **MSR**: Read/write model-specific registers

### Memory Management
- **PMM**: Bitmap-based physical frame allocator
- **VMM**: Virtual address space management
- **Paging**: 4-level page tables with recursive mapping (index 510)
- **Heap**: Free-list kernel heap (kmalloc/kfree)
- **Buddy**: Power-of-2 block allocator for larger allocations
- **TLB**: Invalidation routines

### Interrupt Handling
- **PIC**: Disabled (remapped and masked)
- **LAPIC**: Per-CPU interrupt controller
- **IO APIC**: External interrupt routing
- **Timer**: LAPIC timer for preemptive scheduling

### Storage
- **AHCI**: SATA controller driver (HBA, ports, FIS, PRDT)
- **NVMe**: PCIe SSD driver (queues, admin commands, IO commands)

### Filesystem
- **VFS**: Unified filesystem interface with mount table
- **FAT32**: FAT table, directory entries, cluster chains, FSInfo
- **Ext2**: Superblock, block groups, inodes, indirect blocks
- **Cache**: Block buffer cache (LRU) and page cache

### Synchronization
- **Spinlock**: Atomic test-and-set with PAUSE hint
- **Mutex**: Blocking lock with wait queue
- **Semaphore**: Counting semaphore

### Scheduling
- **Round-Robin**: Fixed quantum preemptive scheduler
- **Context Switch**: Callee-saved register swap via assembly

## Compiler Flags

```
-ffreestanding          No hosted environment assumptions
-nostdlib               No standard library linking
-fno-builtin            No implicit builtin function calls
-mno-red-zone           Disable red zone (required for interrupts)
-mcmodel=large          Support addresses > 2 GB
-fno-stack-protector    No stack canaries (no __stack_chk_fail)
```

### Process Management
- **PCB**: PID, address space, FD table, parent/child, kernel/user stacks
- **Spawn**: Load ELF from VFS, create address space, set up argc/argv on user stack
- **Exec**: Replace current process image with new ELF
- **Exit/Wait**: Process cleanup, parent notification via `waitpid`

### SMP
- **AP Boot**: Trampoline code wakes Application Processors
- **Per-CPU**: Per-CPU data structures and run queues
- **RW Locks**: Reader-writer locks for shared data

### Syscall Interface
- **Entry**: `SYSCALL`/`SYSRET` via MSR configuration
- **Table**: 256-entry dispatch table (SYS_READ, SYS_WRITE, SYS_OPEN, etc.)
- **Path Resolution**: Relative paths resolved using per-process CWD

### User Space
- **C Library**: Minimal libc (string, stdio, stdlib, unistd, syscall wrappers)
- **CRT0**: `_start` pops argc/argv from stack, calls `main`, calls `exit`
- **Init**: PID 1, runs self-tests, launches shell
- **Shell**: Builtins (cd, pwd, env, export, help, exit) + external commands
- **Utilities**: ls, cat, echo, mkdir, rm, clear, touch, uname, wc, stat

### Device Drivers
- **PS/2 Keyboard**: IRQ1 via IO APIC, scancode translation
- **VGA Text Mode**: 80x25 text console with color support
- **E1000 NIC**: Intel e1000 network driver (MAC, basic init)
- **DevFS**: `/dev` pseudo-filesystem (null, zero, kbd)
- **Serial**: UART 16550 for debug output

### Test Framework
- **ktest**: Lightweight unit test framework with KTEST_ASSERT macros
- **Regression Tests**: Heap, PMM, VFS, string function tests
- **Heap Stats**: Allocation tracking, leak detection, block dump

## Build System

- Cross-compiler: `x86_64-elf-gcc` / `x86_64-elf-as`
- Assembler: NASM (for `.asm` files)
- Linker: `x86_64-elf-ld` with custom linker scripts
- ISO: `grub-mkrescue` for bootable CD image
- Emulator: QEMU (`qemu-system-x86_64`)

### Build Workflow
1. `make` — Compile kernel + user programs (MSYS2 with cross-compiler)
2. `make iso` — Create bootable ISO (WSL1 with grub-mkrescue)
3. `make run` — Launch in QEMU with NVMe disk and serial stdio

### User Program Build
- Compiled with `-ffreestanding -nostdlib` (no `-mcmodel=large`)
- Linked with `user.ld` at base address `0x400000`
- CRT0 + libc statically linked
- ELF embedded into kernel via `objcopy`, installed to `/bin` at boot

## API Reference

### Kernel Heap
```c
void *kmalloc(uint64_t size);
void  kfree(void *ptr);
void *krealloc(void *ptr, uint64_t new_size);
void  heap_stats(void);          /* Print leak detection report */
void  heap_dump_blocks(void);    /* Dump all allocated blocks */
```

### Physical Memory
```c
uint64_t pmm_alloc_frame(void);                /* Single 4KB frame */
uint64_t pmm_alloc_frames(uint64_t count);     /* Contiguous frames */
void     pmm_free_frame(uint64_t paddr);
void     pmm_free_frames(uint64_t paddr, uint64_t count);
```

### VFS
```c
int     vfs_open(const char *path, int flags);
int     vfs_close(int fd);
int64_t vfs_read(int fd, void *buf, uint64_t size);
int64_t vfs_write(int fd, const void *buf, uint64_t size);
int64_t vfs_seek(int fd, int64_t offset, int whence);
int     vfs_stat(const char *path, struct vfs_stat *st);
int     vfs_mkdir(const char *path);
int     vfs_readdir(int fd, struct vfs_dirent *entry);
```

### Syscall Numbers
| Number | Name       | Description                    |
|--------|------------|--------------------------------|
| 0      | SYS_READ   | Read from file descriptor      |
| 1      | SYS_WRITE  | Write to file descriptor       |
| 2      | SYS_OPEN   | Open file                      |
| 3      | SYS_CLOSE  | Close file descriptor          |
| 4      | SYS_STAT   | Get file status                |
| 5      | SYS_SEEK   | Seek in file                   |
| 12     | SYS_BRK    | Adjust program break           |
| 16     | SYS_IOCTL  | Device control                 |
| 39     | SYS_GETPID | Get process ID                 |
| 57     | SYS_SPAWN  | Spawn new process              |
| 59     | SYS_EXEC   | Replace process image          |
| 60     | SYS_EXIT   | Exit process                   |
| 61     | SYS_WAITPID| Wait for child                 |
| 78     | SYS_READDIR| Read directory entry           |
| 79     | SYS_GETCWD | Get current working directory  |
| 80     | SYS_CHDIR  | Change directory               |
| 83     | SYS_MKDIR  | Create directory               |
| 255    | SYS_DEBUG  | Debug print to serial+VGA      |
