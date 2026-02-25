#include <stdio.h>
#include <unistd.h>

#define O_CREAT 0x0040

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: touch <file>\n");
        return 1;
    }
    int fd = open(argv[1], O_CREAT);
    if (fd < 0) {
        printf("touch: cannot create '%s'\n", argv[1]);
        return 1;
    }
    close(fd);
    return 0;
}
