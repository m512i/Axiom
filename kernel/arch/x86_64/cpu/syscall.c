#include <syscall.h>
#include <process.h>
#include <vm.h>
#include <types.h>
#include <printf.h>
#include <gdt.h>
#include <msr.h>
#include <log.h>

static int64_t sys_read(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_write(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_open(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_close(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_seek(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_exit(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_brk(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_getpid(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_yield(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_waitpid(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_mmap(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_munmap(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_debug(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_spawn(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_exec(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_readdir(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_stat(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_getcwd(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_chdir(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_mkdir(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_unlink(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_rmdir(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_rename(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_fsync(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_sync(int64_t, int64_t, int64_t, int64_t, int64_t);
static int64_t sys_ioctl(int64_t, int64_t, int64_t, int64_t, int64_t);

static char cwd[256] = "/";
static void resolve_path(const char *rel, char *out, int outsz);

static syscall_fn syscall_table[SYSCALL_MAX] = { 0 };

extern int     vfs_open(const char *path, int flags);
extern int     vfs_close(int fd);
extern int64_t vfs_read(int fd, void *buffer, uint64_t size);
extern int64_t vfs_write(int fd, const void *buffer, uint64_t size);
extern int64_t vfs_seek(int fd, int64_t offset, int whence);
extern int     vfs_readdir(int fd, void *entry);
extern int     vfs_stat(const char *path, void *st);
extern int     vfs_ioctl(int fd, uint64_t request, void *arg);
extern int     vfs_mkdir(const char *path);
extern int     vfs_unlink(const char *path);
extern int     vfs_rename(const char *oldpath, const char *newpath);
extern void    vfs_sync(void);
extern int     vfs_fsync(int fd);

extern void scheduler_yield(void);

void syscall_init(void)
{

    msr_enable_syscall();

    msr_set_syscall_target((uint64_t)syscall_entry,
                            GDT_KERNEL_CODE_SELECTOR,
                            GDT_KERNEL_DATA_SELECTOR);

    syscall_table[SYS_READ]    = sys_read;
    syscall_table[SYS_WRITE]   = sys_write;
    syscall_table[SYS_OPEN]    = sys_open;
    syscall_table[SYS_CLOSE]   = sys_close;
    syscall_table[SYS_SEEK]    = sys_seek;
    syscall_table[SYS_EXIT]    = sys_exit;
    syscall_table[SYS_BRK]     = sys_brk;
    syscall_table[SYS_YIELD]   = sys_yield;
    syscall_table[SYS_GETPID]  = sys_getpid;
    syscall_table[SYS_WAITPID] = sys_waitpid;
    syscall_table[SYS_MMAP]    = sys_mmap;
    syscall_table[SYS_MUNMAP]  = sys_munmap;
    syscall_table[SYS_DEBUG]   = sys_debug;
    syscall_table[SYS_SPAWN]   = sys_spawn;
    syscall_table[SYS_EXEC]    = sys_exec;
    syscall_table[SYS_READDIR] = sys_readdir;
    syscall_table[SYS_STAT]    = sys_stat;
    syscall_table[SYS_GETCWD]  = sys_getcwd;
    syscall_table[SYS_CHDIR]   = sys_chdir;
    syscall_table[SYS_MKDIR]   = sys_mkdir;
    syscall_table[SYS_UNLINK]  = sys_unlink;
    syscall_table[SYS_RMDIR]   = sys_rmdir;
    syscall_table[SYS_RENAME]  = sys_rename;
    syscall_table[SYS_FSYNC]   = sys_fsync;
    syscall_table[SYS_SYNC]    = sys_sync;
    syscall_table[SYS_IOCTL]   = sys_ioctl;

    LOG_OK("SYSC", "SYSCALL/SYSRET configured (LSTAR=%p)", syscall_entry);
}

int64_t syscall_dispatch(int64_t num, int64_t arg1, int64_t arg2,
                          int64_t arg3, int64_t arg4, int64_t arg5)
{
    if (num < 0 || num >= SYSCALL_MAX || !syscall_table[num]) {
        return -1;
    }

    return syscall_table[num](arg1, arg2, arg3, arg4, arg5);
}

static int64_t sys_read(int64_t fd, int64_t buf, int64_t size,
                          int64_t a4, int64_t a5)
{
    (void)a4; (void)a5;
    return vfs_read((int)fd, (void *)buf, (uint64_t)size);
}

static int64_t sys_write(int64_t fd, int64_t buf, int64_t size,
                           int64_t a4, int64_t a5)
{
    (void)a4; (void)a5;

    if (fd == 1 || fd == 2) {
        extern void uart_putchar(char c);
        extern void vga_putchar(char c);
        const char *msg = (const char *)buf;
        for (int64_t i = 0; i < size && msg[i]; i++) {
            uart_putchar(msg[i]);
            vga_putchar(msg[i]);
        }
        return size;
    }
    return vfs_write((int)fd, (const void *)buf, (uint64_t)size);
}

static int64_t sys_open(int64_t path, int64_t flags, int64_t a3,
                          int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    char abs[256];
    resolve_path((const char *)path, abs, sizeof(abs));
    return vfs_open(abs, (int)flags);
}

static int64_t sys_close(int64_t fd, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    return vfs_close((int)fd);
}

static int64_t sys_seek(int64_t fd, int64_t offset, int64_t whence,
                          int64_t a4, int64_t a5)
{
    (void)a4; (void)a5;
    return vfs_seek((int)fd, offset, (int)whence);
}

static int64_t sys_exit(int64_t code, int64_t a2, int64_t a3,
                          int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    process_exit((int)code);
    return 0;
}

static int64_t sys_brk(int64_t addr, int64_t a2, int64_t a3,
                         int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    struct process *p = process_get_current();
    if (!p) return -1;
    return (int64_t)vm_brk(p, (uint64_t)addr);
}

static int64_t sys_getpid(int64_t a1, int64_t a2, int64_t a3,
                            int64_t a4, int64_t a5)
{
    (void)a1; (void)a2; (void)a3; (void)a4; (void)a5;
    struct process *p = process_get_current();
    return p ? (int64_t)p->pid : -1;
}

static int64_t sys_yield(int64_t a1, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a1; (void)a2; (void)a3; (void)a4; (void)a5;
    scheduler_yield();
    return 0;
}

static int64_t sys_waitpid(int64_t pid, int64_t status_ptr, int64_t a3,
                             int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    return process_waitpid((int)pid, (int *)status_ptr);
}

static int64_t sys_mmap(int64_t addr, int64_t length, int64_t prot,
                          int64_t fd, int64_t offset)
{
    struct process *p = process_get_current();
    if (!p) return -1;
    return (int64_t)vm_mmap(p, (uint64_t)addr, (uint64_t)length,
                            (uint32_t)prot, (int)fd, (uint64_t)offset);
}

static int64_t sys_munmap(int64_t addr, int64_t length, int64_t a3,
                            int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    struct process *p = process_get_current();
    if (!p) return -1;
    return (int64_t)vm_munmap(p, (uint64_t)addr, (uint64_t)length);
}

static int64_t sys_debug(int64_t a1, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    const char *msg = (const char *)a1;
    uint64_t len = (uint64_t)a2;
    extern void uart_putchar(char c);
    extern void vga_putchar(char c);
    extern void vga_clear(void);
    for (uint64_t i = 0; i < len && msg[i]; i++) {
        if (msg[i] == '\f') { vga_clear(); continue; }
        uart_putchar(msg[i]);
        vga_putchar(msg[i]);
    }
    return 0;
}

extern int process_spawn_from_fs(const char *path, const char *argstr);

static int64_t sys_spawn(int64_t path, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    return process_spawn_from_fs((const char *)path, (const char *)a2);
}

extern int process_exec(const char *path);

static int64_t sys_exec(int64_t path, int64_t a2, int64_t a3,
                          int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    return process_exec((const char *)path);
}

static int64_t sys_readdir(int64_t fd, int64_t entry_ptr, int64_t a3,
                             int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    return vfs_readdir((int)fd, (void *)entry_ptr);
}

static int64_t sys_stat(int64_t path, int64_t st_ptr, int64_t a3,
                          int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    char abs[256];
    resolve_path((const char *)path, abs, sizeof(abs));
    return vfs_stat(abs, (void *)st_ptr);
}

static void resolve_path(const char *rel, char *out, int outsz)
{
    if (rel[0] == '/') {

        int i = 0;
        while (rel[i] && i < outsz - 1) { out[i] = rel[i]; i++; }
        out[i] = '\0';
        return;
    }

    int pos = 0;
    int ci = 0;
    while (cwd[ci] && pos < outsz - 2) out[pos++] = cwd[ci++];
    if (pos > 0 && out[pos-1] != '/') out[pos++] = '/';
    int ri = 0;
    while (rel[ri] && pos < outsz - 1) out[pos++] = rel[ri++];
    out[pos] = '\0';
}

static int64_t sys_getcwd(int64_t buf, int64_t size, int64_t a3,
                            int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    char *dst = (char *)buf;
    uint64_t sz = (uint64_t)size;
    uint64_t len = 0;
    while (cwd[len] && len < sz - 1) { dst[len] = cwd[len]; len++; }
    dst[len] = '\0';
    return (int64_t)len;
}

static int64_t sys_chdir(int64_t path, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    const char *p = (const char *)path;
    char raw[256];
    int pos = 0;

    if (p[0] == '/') {
        while (p[pos] && pos < 254) { raw[pos] = p[pos]; pos++; }
    } else {
        int ci = 0;
        while (cwd[ci] && pos < 250) raw[pos++] = cwd[ci++];
        if (pos > 0 && raw[pos-1] != '/') raw[pos++] = '/';
        int pi = 0;
        while (p[pi] && pos < 254) raw[pos++] = p[pi++];
    }
    raw[pos] = '\0';

    char norm[256];

    char *parts[64];
    int depth = 0;

    char tmp[256];
    for (int i = 0; i <= pos; i++) tmp[i] = raw[i];
    char *tok = tmp;
    if (*tok == '/') tok++;
    while (*tok) {
        char *start = tok;
        while (*tok && *tok != '/') tok++;
        if (*tok == '/') { *tok = '\0'; tok++; }
        if (start[0] == '.' && start[1] == '.' && start[2] == '\0') {
            if (depth > 0) depth--;
        } else if (start[0] == '.' && start[1] == '\0') {

        } else if (start[0] != '\0') {
            parts[depth++] = start;
        }
    }

    norm[0] = '/'; norm[1] = '\0';
    int npos = 1;
    for (int i = 0; i < depth; i++) {
        if (i > 0) norm[npos++] = '/';
        char *s = parts[i];
        while (*s && npos < 254) norm[npos++] = *s++;
    }
    norm[npos] = '\0';

    if (npos > 1) {
        struct { uint32_t type; uint64_t size; } st;
        if (vfs_stat(norm, &st) < 0) return -1;
        if (st.type != 2) return -1;
    }

    for (int i = 0; i <= npos; i++) cwd[i] = norm[i];
    return 0;
}

static int64_t sys_mkdir(int64_t path, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    char abs[256];
    resolve_path((const char *)path, abs, sizeof(abs));
    return vfs_mkdir(abs);
}

static int64_t sys_unlink(int64_t path, int64_t a2, int64_t a3,
                            int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    char abs[256];
    resolve_path((const char *)path, abs, sizeof(abs));
    return vfs_unlink(abs);
}

static int64_t sys_rmdir(int64_t path, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    char abs[256];
    resolve_path((const char *)path, abs, sizeof(abs));
    return vfs_unlink(abs);
}

static int64_t sys_rename(int64_t oldpath, int64_t newpath, int64_t a3,
                            int64_t a4, int64_t a5)
{
    (void)a3; (void)a4; (void)a5;
    char abs_old[256], abs_new[256];
    resolve_path((const char *)oldpath, abs_old, sizeof(abs_old));
    resolve_path((const char *)newpath, abs_new, sizeof(abs_new));
    return vfs_rename(abs_old, abs_new);
}

static int64_t sys_fsync(int64_t fd, int64_t a2, int64_t a3,
                           int64_t a4, int64_t a5)
{
    (void)a2; (void)a3; (void)a4; (void)a5;
    return vfs_fsync((int)fd);
}

static int64_t sys_sync(int64_t a1, int64_t a2, int64_t a3,
                          int64_t a4, int64_t a5)
{
    (void)a1; (void)a2; (void)a3; (void)a4; (void)a5;
    vfs_sync();
    return 0;
}

static int64_t sys_ioctl(int64_t fd, int64_t request, int64_t arg,
                           int64_t a4, int64_t a5)
{
    (void)a4; (void)a5;
    return vfs_ioctl((int)fd, (uint64_t)request, (void *)arg);
}
