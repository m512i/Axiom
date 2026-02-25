#ifndef _AXIOM_SCHED_H
#define _AXIOM_SCHED_H

#include <types.h>

#define THREAD_READY        0
#define THREAD_RUNNING      1
#define THREAD_BLOCKED      2
#define THREAD_TERMINATED   3

void     scheduler_init(void);
void     scheduler_start(void);
void     scheduler_tick(void);
void     scheduler_yield(void);
void     scheduler_block_current(void);
void     scheduler_unblock(uint64_t tid);
uint64_t scheduler_get_current_tid(void);

uint64_t thread_create(void (*entry)(void *), void *arg, const char *name);
void     thread_exit(void);

void context_switch(uint64_t *old_rsp, uint64_t new_rsp);

#endif
