#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char path[256];

    if (argc > 1) {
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
    } else {
        getcwd(path, sizeof(path));
    }

    int fd = open(path, 0);
    if (fd < 0) {
        printf("ls: cannot open '%s'\n", path);
        return 1;
    }

    struct dirent entry;
    int count = 0;
    while (readdir(fd, &entry) == 0) {
        if (entry.name[0] == '\0') continue;
        if (entry.type == 2) {
            printf("  %s/\n", entry.name);
        } else {
            printf("  %-20s %lu bytes\n", entry.name, (unsigned long)entry.size);
        }
        count++;
    }

    if (count == 0) {
        printf("  (empty)\n");
    }

    close(fd);
    return 0;
}
