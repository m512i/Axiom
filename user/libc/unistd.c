#include <unistd.h>
#include <syscall.h>

ssize_t read(int fd, void *buf, size_t count)
{
    return (ssize_t)syscall3(SYS_READ, fd, (int64_t)buf, (int64_t)count);
}

ssize_t write(int fd, const void *buf, size_t count)
{
    return (ssize_t)syscall3(SYS_WRITE, fd, (int64_t)buf, (int64_t)count);
}

int open(const char *path, int flags)
{
    return (int)syscall2(SYS_OPEN, (int64_t)path, flags);
}

int close(int fd)
{
    return (int)syscall1(SYS_CLOSE, fd);
}

int64_t seek(int fd, int64_t offset, int whence)
{
    return syscall3(SYS_SEEK, fd, offset, whence);
}

int ioctl(int fd, uint64_t request, void *arg)
{
    return (int)syscall3(SYS_IOCTL, fd, (int64_t)request, (int64_t)arg);
}

int readdir(int fd, struct dirent *entry)
{
    return (int)syscall2(SYS_READDIR, fd, (int64_t)entry);
}

int fstat(const char *path, struct stat_info *st)
{
    return (int)syscall2(SYS_STAT, (int64_t)path, (int64_t)st);
}

int mkdir(const char *path)
{
    return (int)syscall1(SYS_MKDIR, (int64_t)path);
}

int chdir(const char *path)
{
    return (int)syscall1(SYS_CHDIR, (int64_t)path);
}

int unlink(const char *path)
{
    return (int)syscall1(SYS_UNLINK, (int64_t)path);
}

int rmdir(const char *path)
{
    return (int)syscall1(SYS_RMDIR, (int64_t)path);
}

int rename(const char *oldpath, const char *newpath)
{
    return (int)syscall2(SYS_RENAME, (int64_t)oldpath, (int64_t)newpath);
}

int fsync(int fd)
{
    return (int)syscall1(SYS_FSYNC, fd);
}

void sync(void)
{
    syscall0(SYS_SYNC);
}

int getcwd(char *buf, size_t size)
{
    return (int)syscall2(SYS_GETCWD, (int64_t)buf, (int64_t)size);
}

int64_t getpid(void)
{
    return syscall0(SYS_GETPID);
}

int spawn(const char *path, const char *argstr)
{
    return (int)syscall2(SYS_SPAWN, (int64_t)path, (int64_t)argstr);
}

int exec(const char *path)
{
    return (int)syscall1(SYS_EXEC, (int64_t)path);
}

int waitpid(int pid, int *status)
{
    return (int)syscall2(SYS_WAITPID, pid, (int64_t)status);
}

void yield(void)
{
    syscall0(SYS_YIELD);
}

uint64_t brk(uint64_t addr)
{
    return (uint64_t)syscall1(SYS_BRK, (int64_t)addr);
}

void *mmap(void *addr, size_t length, int prot, int fd, uint64_t offset)
{
    int64_t ret = syscall5(SYS_MMAP, (int64_t)addr, (int64_t)length,
                           prot, fd, (int64_t)offset);
    return (void *)ret;
}

int munmap(void *addr, size_t length)
{
    return (int)syscall2(SYS_MUNMAP, (int64_t)addr, (int64_t)length);
}

void debug_print(const char *msg, size_t len)
{
    syscall2(SYS_DEBUG, (int64_t)msg, (int64_t)len);
}
