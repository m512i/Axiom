#ifndef _AXIOM_USER_UNISTD_H
#define _AXIOM_USER_UNISTD_H

#include <axiom.h>

ssize_t read(int fd, void *buf, size_t count);
ssize_t write(int fd, const void *buf, size_t count);
int     open(const char *path, int flags);
int     close(int fd);
int64_t seek(int fd, int64_t offset, int whence);
int     ioctl(int fd, uint64_t request, void *arg);

struct dirent {
    char     name[256];
    uint32_t type;
    uint64_t inode;
    uint64_t size;
};

struct stat_info {
    uint32_t type;
    uint64_t size;
    uint64_t blocks;
    uint32_t permissions;
    uint64_t inode;
    uint64_t created;
    uint64_t modified;
    uint64_t accessed;
};

int     readdir(int fd, struct dirent *entry);
int     fstat(const char *path, struct stat_info *st);
int     mkdir(const char *path);
int     rmdir(const char *path);
int     unlink(const char *path);
int     rename(const char *oldpath, const char *newpath);
int     fsync(int fd);
void    sync(void);
int     chdir(const char *path);
int     getcwd(char *buf, size_t size);

int64_t getpid(void);
int     spawn(const char *path, const char *argstr);
int     exec(const char *path);
int     waitpid(int pid, int *status);
void    yield(void);

uint64_t brk(uint64_t addr);
void    *mmap(void *addr, size_t length, int prot, int fd, uint64_t offset);
int      munmap(void *addr, size_t length);

void    debug_print(const char *msg, size_t len);

#endif
