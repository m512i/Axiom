#include <process.h>
#include <syscall.h>
#include <vm.h>
#include <types.h>
#include <printf.h>
#include <string.h>
#include <mm.h>
#include <log.h>

#define KERNEL_VMA          0xFFFFFFFF80000000ULL
#define KERNEL_STACK_PAGES  4

struct address_space;
extern struct address_space *vmm_create_address_space(void);
extern void vmm_switch_address_space(struct address_space *space);
extern void vmm_free_address_space(struct address_space *space);

extern uint64_t pmm_alloc_frame(void);
extern uint64_t pmm_alloc_frames(uint64_t count);
extern void pmm_free_frame(uint64_t paddr);
extern void pmm_free_frames(uint64_t paddr, uint64_t count);

extern int vmm_map_user_page(struct address_space *space, uint64_t vaddr,
                              uint64_t paddr, uint64_t flags);

extern void tss_set_rsp0(uint64_t rsp0);

extern void return_to_usermode(uint64_t rip, uint64_t rsp);
extern uint64_t syscall_kernel_rsp;

extern int  save_context(uint64_t buf[8]);
extern void restore_context(uint64_t buf[8], uint64_t val);

extern int     vfs_open(const char *path, int flags);
extern int     vfs_close(int fd);
extern int64_t vfs_read(int fd, void *buffer, uint64_t size);
extern int64_t vfs_write(int fd, const void *buffer, uint64_t size);

extern void scheduler_yield(void);

static struct process procs[MAX_PROCESSES];
static uint32_t next_pid = 1;
static uint32_t current_pid = 0;

void process_init(void)
{
    memset(procs, 0, sizeof(procs));
    next_pid = 1;
    current_pid = 0;

    LOG_OK("PROC", "Process subsystem initialized (max %d)", MAX_PROCESSES);
}

struct process *process_create(const char *name)
{

    int slot = -1;
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (!procs[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) return (void *)0;

    struct process *p = &procs[slot];
    memset(p, 0, sizeof(*p));

    p->pid = next_pid++;
    p->ppid = current_pid;
    p->state = PROC_READY;
    p->active = 1;
    p->waiting_for = 0;
    p->wait_ready = 0;

    strncpy(p->name, name, 31);
    p->name[31] = '\0';

    struct process *parent = process_get_current();
    for (int j = 0; j < PROC_MAX_CHILDREN; j++) {
        p->children[j] = 0;
    }
    if (parent) {
        for (int j = 0; j < PROC_MAX_CHILDREN; j++) {
            if (parent->children[j] == 0) {
                parent->children[j] = p->pid;
                break;
            }
        }
    }

    p->addr_space = vmm_create_address_space();
    if (!p->addr_space) {
        p->active = 0;
        LOG_ERROR("PROC", "Failed to create address space for '%s'", name);
        return (void *)0;
    }

    uint64_t kstack_phys = pmm_alloc_frames(KERNEL_STACK_PAGES);
    if (kstack_phys == 0) {
        p->active = 0;
        LOG_ERROR("PROC", "Failed to allocate kernel stack for '%s'", name);
        return (void *)0;
    }
    p->kernel_stack = kstack_phys + KERNEL_VMA;
    p->kernel_stack_top = p->kernel_stack + (KERNEL_STACK_PAGES * 4096);

    uint64_t user_stack_base = USER_STACK_TOP - (USER_STACK_PAGES * 4096);
    for (int i = 0; i < USER_STACK_PAGES; i++) {
        uint64_t frame = pmm_alloc_frame();
        if (frame == 0) {
            p->active = 0;
            return (void *)0;
        }

        uint64_t flags = (1ULL << 0) | (1ULL << 1) | (1ULL << 2);
        if (vmm_map_user_page(p->addr_space,
                           user_stack_base + i * 4096, frame, flags) != 0) {
            p->active = 0;
            LOG_ERROR("PROC", "Failed to map user stack for '%s'", name);
            return (void *)0;
        }
    }
    p->user_stack_top = USER_STACK_TOP;

    vma_create(p->addr_space, user_stack_base, USER_STACK_PAGES * 4096,
               VMA_READ | VMA_WRITE | VMA_USER, VMA_STACK);

    LOG_INFO("PROC", "Created process '%s' (PID=%u, PPID=%u)",
             name, p->pid, p->ppid);
    return p;
}

struct process *process_get_current(void)
{
    if (current_pid == 0) return (void *)0;
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (procs[i].active && procs[i].pid == current_pid) {
            return &procs[i];
        }
    }
    return (void *)0;
}

struct process *process_get(uint32_t pid)
{
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (procs[i].active && procs[i].pid == pid) {
            return &procs[i];
        }
    }
    return (void *)0;
}

void process_exit(int code)
{
    struct process *p = process_get_current();
    if (!p) {
        LOG_ERROR("PROC", "process_exit called with no current process");
        return;
    }

    LOG_INFO("PROC", "Process '%s' (PID=%u) exited with code %d",
             p->name, p->pid, code);

    p->state = PROC_ZOMBIE;
    p->exit_code = code;

    for (int i = 0; i < PROC_MAX_CHILDREN; i++) {
        if (p->children[i] != 0) {
            struct process *child = process_get(p->children[i]);
            if (child) child->ppid = 0;
            p->children[i] = 0;
        }
    }

    if (p->kernel_stack) {
        uint64_t phys = p->kernel_stack - KERNEL_VMA;
        pmm_free_frames(phys, KERNEL_STACK_PAGES);
        p->kernel_stack = 0;
    }

    struct process *parent = process_get(p->ppid);
    if (parent && parent->ctx_buf[6] != 0) {
        if (parent->state == PROC_BLOCKED &&
            (parent->waiting_for == (int)p->pid || parent->waiting_for == -1)) {

            parent->wait_status = code;
            parent->wait_ready = 1;

            LOG_INFO("PROC", "Resuming parent '%s' (PID=%u)", parent->name, parent->pid);

            restore_context(parent->ctx_buf, (uint64_t)p->pid);
        }
    }

    p->active = 0;

    current_pid = 0;

    extern uint64_t *paging_get_kernel_pml4(void);
    extern void paging_load_cr3(uint64_t);
    paging_load_cr3((uint64_t)paging_get_kernel_pml4());

    scheduler_yield();

    for (;;) __asm__ volatile ("hlt");
}

int process_waitpid(int pid, int *status)
{
    struct process *p = process_get_current();
    if (!p) return -1;

    if (pid > 0) {
        struct process *child = process_get((uint32_t)pid);
        if (!child || child->ppid != p->pid) return -1;

        if (child->state == PROC_ZOMBIE) {
            if (status) *status = child->exit_code;
            child->active = 0;
            return pid;
        }
    }

    p->waiting_for = pid;
    p->wait_ready = 0;
    p->state = PROC_BLOCKED;

    scheduler_yield();

    if (p->wait_ready) {
        if (status) *status = p->wait_status;
        p->waiting_for = 0;
        return pid > 0 ? pid : 0;
    }

    p->waiting_for = 0;
    return -1;
}

int process_spawn_from_fs(const char *path, const char *argstr)
{

    char kpath[128];
    char kargs[256];
    int pi = 0;
    while (path[pi] && pi < 126) { kpath[pi] = path[pi]; pi++; }
    kpath[pi] = '\0';

    int ai = 0;
    if (argstr) {
        while (argstr[ai] && ai < 254) { kargs[ai] = argstr[ai]; ai++; }
    }
    kargs[ai] = '\0';

    int fd = vfs_open(kpath, 0 );
    if (fd < 0) {
        LOG_ERROR("PROC", "spawn: cannot open '%s'", kpath);
        return -1;
    }

    #define SPAWN_BUF_SIZE (64 * 1024)
    uint64_t buf_phys = pmm_alloc_frames(SPAWN_BUF_SIZE / 4096);
    if (buf_phys == 0) {
        vfs_close(fd);
        return -1;
    }
    uint8_t *buf = (uint8_t *)(buf_phys + KERNEL_VMA);
    memset(buf, 0, SPAWN_BUF_SIZE);

    int64_t total = 0;
    while (total < SPAWN_BUF_SIZE) {
        int64_t n = vfs_read(fd, buf + total, SPAWN_BUF_SIZE - total);
        if (n <= 0) break;
        total += n;
    }
    vfs_close(fd);

    if (total < 64) {
        pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
        LOG_ERROR("PROC", "spawn: '%s' too small (%ld bytes)", kpath, total);
        return -1;
    }

    char name_buf[32];
    const char *name_src = kpath;
    const char *p = kpath;
    while (*p) { if (*p == '/') name_src = p + 1; p++; }
    int ni = 0;
    while (name_src[ni] && ni < 31) { name_buf[ni] = name_src[ni]; ni++; }
    name_buf[ni] = '\0';

    struct process *child = process_create(name_buf);
    if (!child) {
        pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
        return -1;
    }

    if (elf_load(child, buf, (uint64_t)total) != 0) {
        child->active = 0;
        pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
        return -1;
    }

    pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);

    struct process *parent = process_get_current();
    {
        int kbd_fd = vfs_open("/dev/kbd", 0);
        (void)kbd_fd;  
    }

    char *arg_starts[32];
    int   arg_lens[32];
    int argc = 0;
    {
        char *tok = kargs;
        while (*tok && argc < 31) {
            while (*tok == ' ') tok++;
            if (*tok == '\0') break;
            char *start = tok;
            while (*tok && *tok != ' ') tok++;
            arg_starts[argc] = start;
            arg_lens[argc] = (int)(tok - start);
            argc++;
        }
    }

    if (argc == 0) {
        arg_starts[0] = name_buf;
        int len = 0; while (name_buf[len]) len++;
        arg_lens[0] = len;
        argc = 1;
    }

    uint32_t child_pid_val = child->pid;

    if (parent) {
        int resumed = save_context(parent->ctx_buf);
        if (resumed != 0) {

            current_pid = parent->pid;
            syscall_kernel_rsp = parent->kernel_stack_top;
            tss_set_rsp0(parent->kernel_stack_top);
            vmm_switch_address_space(parent->addr_space);
            parent->state = PROC_RUNNING;
            return (int)resumed;
        }

        parent->state = PROC_BLOCKED;
        parent->waiting_for = (int)child->pid;
    }

    syscall_kernel_rsp = child->kernel_stack_top;
    tss_set_rsp0(child->kernel_stack_top);
    vmm_switch_address_space(child->addr_space);

    child->state = PROC_RUNNING;
    child->ppid = parent ? parent->pid : 0;
    current_pid = child->pid;

    uint64_t stk = child->user_stack_top;

    char *arg_ptrs[32];
    for (int i = 0; i < argc; i++) {
        stk -= (uint64_t)(arg_lens[i] + 1);
        char *dst = (char *)stk;
        for (int j = 0; j < arg_lens[i]; j++) dst[j] = arg_starts[i][j];
        dst[arg_lens[i]] = '\0';
        arg_ptrs[i] = (char *)stk;
    }

    stk &= ~7ULL;

    stk -= 8;
    *(uint64_t *)stk = 0;

    for (int i = argc - 1; i >= 0; i--) {
        stk -= 8;
        *(uint64_t *)stk = (uint64_t)arg_ptrs[i];
    }
    uint64_t argv_base = stk;

    stk &= ~15ULL;

    stk -= 8;
    *(uint64_t *)stk = argv_base;

    stk -= 8;
    *(uint64_t *)stk = (uint64_t)argc;

    child->user_stack_top = stk;

    LOG_OK("PROC", "Spawning '%s' (PID=%u) at entry=%016lx argc=%d",
           name_buf, child->pid, child->entry_point, argc);

    return_to_usermode(child->entry_point, child->user_stack_top);

    for (;;) __asm__ volatile ("hlt");
}

int process_exec(const char *path)
{
    struct process *p = process_get_current();
    if (!p) return -1;

    int fd = vfs_open(path, 0);
    if (fd < 0) {
        LOG_ERROR("PROC", "exec: cannot open '%s'", path);
        return -1;
    }

    uint64_t buf_phys = pmm_alloc_frames(SPAWN_BUF_SIZE / 4096);
    if (buf_phys == 0) {
        vfs_close(fd);
        return -1;
    }
    uint8_t *buf = (uint8_t *)(buf_phys + KERNEL_VMA);
    memset(buf, 0, SPAWN_BUF_SIZE);

    int64_t total = 0;
    while (total < SPAWN_BUF_SIZE) {
        int64_t n = vfs_read(fd, buf + total, SPAWN_BUF_SIZE - total);
        if (n <= 0) break;
        total += n;
    }
    vfs_close(fd);

    if (total < 64) {
        pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
        return -1;
    }

    struct address_space *old_space = p->addr_space;
    p->addr_space = vmm_create_address_space();
    if (!p->addr_space) {
        p->addr_space = old_space;
        pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
        return -1;
    }

    uint64_t user_stack_base = USER_STACK_TOP - (USER_STACK_PAGES * 4096);
    for (int i = 0; i < USER_STACK_PAGES; i++) {
        uint64_t frame = pmm_alloc_frame();
        if (frame == 0) {
            pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
            return -1;
        }
        uint64_t flags = (1ULL << 0) | (1ULL << 1) | (1ULL << 2);
        if (vmm_map_user_page(p->addr_space, user_stack_base + i * 4096, frame, flags) != 0) {
            p->addr_space = old_space;
            pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
            return -1;
        }
    }
    p->user_stack_top = USER_STACK_TOP;

    vma_create(p->addr_space, user_stack_base, USER_STACK_PAGES * 4096,
               VMA_READ | VMA_WRITE | VMA_USER, VMA_STACK);

    if (elf_load(p, buf, (uint64_t)total) != 0) {

        p->addr_space = old_space;
        pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);
        return -1;
    }

    pmm_free_frames(buf_phys, SPAWN_BUF_SIZE / 4096);

    const char *name = path;
    const char *pp = path;
    while (*pp) { if (*pp == '/') name = pp + 1; pp++; }
    strncpy(p->name, name, 31);
    p->name[31] = '\0';

    vmm_switch_address_space(p->addr_space);
    vmm_free_address_space(old_space);

    {
        uint64_t stk = p->user_stack_top;
        int nlen = 0;
        while (name[nlen]) nlen++;
        stk -= (uint64_t)(nlen + 1);
        char *dst = (char *)stk;
        for (int i = 0; i < nlen; i++) dst[i] = name[i];
        dst[nlen] = '\0';
        uint64_t name_addr = stk;
        stk &= ~7ULL;
        stk -= 8; *(uint64_t *)stk = 0;
        stk -= 8; *(uint64_t *)stk = name_addr;
        uint64_t argv_base = stk;
        stk &= ~15ULL;
        stk -= 8; *(uint64_t *)stk = argv_base;
        stk -= 8; *(uint64_t *)stk = 1;
        p->user_stack_top = stk;
    }

    return_to_usermode(p->entry_point, p->user_stack_top);

    return 0;
}

int process_spawn(const void *elf_data, uint64_t elf_size, const char *name)
{
    struct process *p = process_create(name);
    if (!p) return -1;

    if (elf_load(p, elf_data, elf_size) != 0) {
        LOG_ERROR("PROC", "Failed to load ELF for '%s'", name);
        p->active = 0;
        return -1;
    }

    syscall_kernel_rsp = p->kernel_stack_top;

    tss_set_rsp0(p->kernel_stack_top);

    vmm_switch_address_space(p->addr_space);

    p->state = PROC_RUNNING;
    current_pid = p->pid;

    {
        uint64_t stk = p->user_stack_top;

        int nlen = 0;
        while (name[nlen]) nlen++;
        stk -= (uint64_t)(nlen + 1);
        char *dst = (char *)stk;
        for (int i = 0; i < nlen; i++) dst[i] = name[i];
        dst[nlen] = '\0';
        uint64_t name_addr = stk;
        stk &= ~7ULL;

        stk -= 8; *(uint64_t *)stk = 0;

        stk -= 8; *(uint64_t *)stk = name_addr;
        uint64_t argv_base = stk;

        stk &= ~15ULL;

        stk -= 8; *(uint64_t *)stk = argv_base;

        stk -= 8; *(uint64_t *)stk = 1;
        p->user_stack_top = stk;
    }

    LOG_OK("PROC", "Spawning '%s' (PID=%u) at entry=%016lx, stack=%016lx",
           name, p->pid, p->entry_point, p->user_stack_top);

    return_to_usermode(p->entry_point, p->user_stack_top);

    return 0;
}
