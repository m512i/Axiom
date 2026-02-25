#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: cat <file> [file2 ...]\n");
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], 0);
        if (fd < 0) {
            printf("cat: cannot open '%s'\n", argv[i]);
            continue;
        }
        char buf[512];
        ssize_t n;
        char last = '\n';
        while ((n = read(fd, buf, sizeof(buf))) > 0) {
            write(1, buf, (size_t)n);
            last = buf[n - 1];
        }
        close(fd);
        if (last != '\n') {
            write(1, "\n", 1);
        }
    }
    return 0;
}
