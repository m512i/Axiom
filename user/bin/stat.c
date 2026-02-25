#include <stdio.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: stat <path>\n");
        return 1;
    }

    struct stat_info st;
    if (fstat(argv[1], &st) < 0) {
        printf("stat: cannot stat '%s'\n", argv[1]);
        return 1;
    }

    printf("  File: %s\n", argv[1]);
    printf("  Type: %s\n", st.type == 2 ? "directory" : "file");
    printf("  Size: %lu bytes\n", (unsigned long)st.size);
    return 0;
}
