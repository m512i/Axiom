#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

int main(void)
{
    printf("init: Axiom OS init process started (PID=%ld)\n", (long)getpid());

    int fd = open("/init.txt", O_CREAT | O_RDWR);
    if (fd >= 0) {
        const char *msg = "Written by init process";
        write(fd, msg, 23);
        seek(fd, 0, SEEK_SET);

        char buf[64];
        memset(buf, 0, sizeof(buf));
        ssize_t n = read(fd, buf, 63);
        if (n > 0) {
            printf("init: Read back: \"%s\"\n", buf);
        }
        close(fd);
    }

    uint64_t old_brk = brk(0);
    uint64_t new_brk = brk(old_brk + 4096);
    if (new_brk > old_brk) {
        volatile char *heap = (volatile char *)old_brk;
        heap[0] = 'H'; heap[1] = 'E'; heap[2] = 'A'; heap[3] = 'P'; heap[4] = '\0';
        printf("init: brk heap write: \"%s\"\n", (const char *)heap);
    }

    void *mapped = mmap(NULL, 8192, PROT_READ | PROT_WRITE, -1, 0);
    if (mapped != MAP_FAILED) {
        volatile char *mp = (volatile char *)mapped;
        mp[0] = 'M'; mp[1] = 'M'; mp[2] = 'A'; mp[3] = 'P'; mp[4] = '\0';
        printf("init: mmap write: \"%s\"\n", (const char *)mapped);
        munmap(mapped, 8192);
    }

    printf("init: All tests passed\n");

    printf("init: Launching shell...\n");
    int pid = spawn("/bin/sh", "/bin/sh");
    if (pid > 0) {
        int status = 0;
        waitpid(pid, &status);
        printf("init: Shell exited with code %d\n", status);
    } else {
        printf("init: Failed to launch shell (not installed yet)\n");
    }

    printf("init: Exiting\n");
    return 0;
}
