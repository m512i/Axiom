#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: wc <file>\n");
        return 1;
    }

    int fd = open(argv[1], 0);
    if (fd < 0) {
        printf("wc: cannot open '%s'\n", argv[1]);
        return 1;
    }

    int lines = 0, words = 0, bytes = 0;
    int in_word = 0;
    char c;

    while (read(fd, &c, 1) == 1) {
        bytes++;
        if (c == '\n') lines++;
        if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
            in_word = 0;
        } else {
            if (!in_word) { words++; in_word = 1; }
        }
    }

    close(fd);
    printf("  %d  %d  %d %s\n", lines, words, bytes, argv[1]);
    return 0;
}
