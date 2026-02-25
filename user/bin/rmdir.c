#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: rmdir <dir>\n");
        return 1;
    }

    char path[256];
    if (argv[1][0] == '/') {
        strncpy(path, argv[1], sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
    } else {
        getcwd(path, sizeof(path));
        size_t len = strlen(path);
        if (len > 1 || path[0] != '/') {
            if (len + 1 < sizeof(path)) {
                path[len] = '/';
                path[len + 1] = '\0';
                len++;
            }
        }
        strncpy(path + len, argv[1], sizeof(path) - len - 1);
        path[sizeof(path) - 1] = '\0';
    }

    if (rmdir(path) != 0) {
        printf("rmdir: cannot remove '%s'\n", argv[1]);
        return 1;
    }
    return 0;
}
