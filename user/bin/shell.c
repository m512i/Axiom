#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#define MAX_LINE    256
#define MAX_ARGS    32
#define MAX_ENV     32
#define MAX_PATH    256

static char env_keys[MAX_ENV][64];
static char env_vals[MAX_ENV][128];
static int  env_count = 0;

static const char *env_get(const char *key)
{
    for (int i = 0; i < env_count; i++) {
        if (strcmp(env_keys[i], key) == 0)
            return env_vals[i];
    }
    return NULL;
}

static void env_set(const char *key, const char *val)
{
    for (int i = 0; i < env_count; i++) {
        if (strcmp(env_keys[i], key) == 0) {
            strncpy(env_vals[i], val, 127);
            env_vals[i][127] = '\0';
            return;
        }
    }
    if (env_count < MAX_ENV) {
        strncpy(env_keys[env_count], key, 63);
        env_keys[env_count][63] = '\0';
        strncpy(env_vals[env_count], val, 127);
        env_vals[env_count][127] = '\0';
        env_count++;
    }
}

static int resolve_path(const char *cmd, char *resolved, int resolved_size)
{
    if (cmd[0] == '/' || (cmd[0] == '.' && cmd[1] == '/')) {
        strncpy(resolved, cmd, resolved_size - 1);
        resolved[resolved_size - 1] = '\0';
        return 0;
    }

    const char *path = env_get("PATH");
    if (!path) path = "/bin";

    char pathbuf[256];
    strncpy(pathbuf, path, 255);
    pathbuf[255] = '\0';

    char *p = pathbuf;
    while (*p) {
        char *start = p;
        while (*p && *p != ':') p++;
        char saved = *p;
        *p = '\0';
        int len = 0;
        const char *s = start;
        while (*s && len < resolved_size - 2) resolved[len++] = *s++;
        if (len > 0 && resolved[len-1] != '/') resolved[len++] = '/';
        s = cmd;
        while (*s && len < resolved_size - 1) resolved[len++] = *s++;
        resolved[len] = '\0';

        int fd = open(resolved, 0);
        if (fd >= 0) {
            close(fd);
            return 0;
        }

        if (saved == '\0') break;
        p++;
    }

    strncpy(resolved, cmd, resolved_size - 1);
    resolved[resolved_size - 1] = '\0';
    return -1;
}

static int parse_args(char *line, char *argv[], int max_args)
{
    int argc = 0;
    char *p = line;

    while (*p && argc < max_args - 1) {
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '\0') break;

        if (*p == '"') {
            p++;
            argv[argc++] = p;
            while (*p && *p != '"') p++;
            if (*p == '"') *p++ = '\0';
        } else {
            argv[argc++] = p;
            while (*p && *p != ' ' && *p != '\t') p++;
            if (*p) *p++ = '\0';
        }
    }
    argv[argc] = NULL;
    return argc;
}

static int builtin_cd(int argc, char *argv[])
{
    const char *dir = (argc > 1) ? argv[1] : "/";
    if (chdir(dir) != 0) {
        printf("cd: %s: No such directory\n", dir);
        return 1;
    }
    return 0;
}

static int builtin_pwd(void)
{
    char cwd[256];
    getcwd(cwd, sizeof(cwd));
    printf("%s\n", cwd);
    return 0;
}

static int builtin_help(void)
{
    printf("Axiom OS Shell - Built-in commands:\n");
    printf("  cd [dir]       - Change directory\n");
    printf("  pwd            - Print working directory\n");
    printf("  env            - Show environment variables\n");
    printf("  export K=V     - Set environment variable\n");
    printf("  help           - Show this help\n");
    printf("  exit [code]    - Exit shell\n");
    printf("\nExternal commands: ls, cat, echo, mkdir, rm, clear,\n");
    printf("  touch, uname, wc, stat\n");
    return 0;
}

static int builtin_env(void)
{
    for (int i = 0; i < env_count; i++) {
        printf("%s=%s\n", env_keys[i], env_vals[i]);
    }
    return 0;
}

static int builtin_export(int argc, char *argv[])
{
    if (argc < 2) {
        builtin_env();
        return 0;
    }

    char *eq = strchr(argv[1], '=');
    if (!eq) {
        printf("export: usage: export KEY=VALUE\n");
        return 1;
    }
    *eq = '\0';
    env_set(argv[1], eq + 1);
    return 0;
}

static void build_argstr(int argc, char *argv[], char *argstr, int size)
{
    int pos = 0;
    for (int i = 0; i < argc && pos < size - 2; i++) {
        if (i > 0) argstr[pos++] = ' ';
        char *s = argv[i];
        while (*s && pos < size - 1) argstr[pos++] = *s++;
    }
    argstr[pos] = '\0';
}

static int exec_external(int argc, char *argv[])
{
    char resolved[MAX_PATH];
    resolve_path(argv[0], resolved, sizeof(resolved));

    char argstr[MAX_LINE];
    build_argstr(argc, argv, argstr, sizeof(argstr));

    int pid = spawn(resolved, argstr);
    if (pid < 0) {
        printf("%s: command not found\n", argv[0]);
        return 127;
    }

    int status = 0;
    waitpid(pid, &status);
    return status;
}

static int read_line(char *buf, int size)
{
    int i = 0;
    while (i < size - 1) {
        char c = 0;
        ssize_t n = read(0, &c, 1);
        if (n <= 0) {
            yield();
            continue;
        }

        if (c == '\n' || c == '\r') {
            putchar('\n');
            break;
        }
        if (c == '\b' || c == 127) {
            if (i > 0) {
                i--;
                printf("\b \b");
            }
            continue;
        }
        if (c >= 32 && c < 127) {
            buf[i++] = c;
            putchar(c);
        }
    }
    buf[i] = '\0';
    return i;
}

int main(void)
{
    env_set("PATH", "/bin");
    env_set("HOME", "/");
    env_set("SHELL", "/bin/sh");

    printf("Axiom OS Shell v0.1\nType 'help' for commands.\n\n");

    char line[MAX_LINE];
    char *argv[MAX_ARGS];

    for (;;) {
        char cwd[64];
        getcwd(cwd, sizeof(cwd));
        printf("axiom:%s$ ", cwd);

        if (read_line(line, sizeof(line)) == 0)
            continue;

        int argc = parse_args(line, argv, MAX_ARGS);
        if (argc == 0) continue;

        int ret = -1;
        if (strcmp(argv[0], "cd") == 0) {
            ret = builtin_cd(argc, argv);
        } else if (strcmp(argv[0], "pwd") == 0) {
            ret = builtin_pwd();
        } else if (strcmp(argv[0], "help") == 0) {
            ret = builtin_help();
        } else if (strcmp(argv[0], "env") == 0) {
            ret = builtin_env();
        } else if (strcmp(argv[0], "export") == 0) {
            ret = builtin_export(argc, argv);
        } else if (strcmp(argv[0], "exit") == 0) {
            int code = (argc > 1) ? atoi(argv[1]) : 0;
            exit(code);
        } else {
            ret = exec_external(argc, argv);
        }

        (void)ret;
    }

    return 0;
}
