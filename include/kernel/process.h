#ifndef _AXIOM_PROCESS_H
#define _AXIOM_PROCESS_H

#include <types.h>

#define PROC_READY          0
#define PROC_RUNNING        1
#define PROC_BLOCKED        2
#define PROC_ZOMBIE         3

#define MAX_PROCESSES       64
#define PROC_MAX_CHILDREN   16
#define USER_STACK_PAGES    4          /* 16 KB user stack */
#define USER_STACK_TOP      0x00007FFFFFF00000ULL

struct process {
    uint32_t pid;
    uint32_t ppid;
    uint32_t state;
    int      exit_code;
    struct address_space *addr_space;  
    uint64_t kernel_stack;             
    uint64_t kernel_stack_top;         
    uint64_t entry_point;              
    uint64_t user_stack_top;           
    uint64_t brk;
    uint32_t children[PROC_MAX_CHILDREN]; 
    int      waiting_for;              
    int      wait_status;              
    int      wait_ready;               
    char     name[32];
    int      active;
    uint64_t ctx_buf[8];               /* Saved context for parent resume (save_context/restore_context) */
};

struct address_space;

void             process_init(void);
struct process  *process_create(const char *name);
struct process  *process_get_current(void);
struct process  *process_get(uint32_t pid);
void             process_exit(int code);
int              process_spawn(const void *elf_data, uint64_t elf_size, const char *name);
int              process_waitpid(int pid, int *status);
int              elf_load(struct process *proc, const void *elf_data, uint64_t elf_size);

#endif 
