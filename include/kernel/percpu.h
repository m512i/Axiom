#ifndef _AXIOM_PERCPU_H
#define _AXIOM_PERCPU_H

#include <types.h>

#define MAX_CPUS    64

struct percpu {
    uint32_t apic_id;
    uint32_t cpu_index;
    uint64_t stack_top;             
    int      online;
    int      scheduler_ready;
    uint32_t run_queue[128];        
    uint32_t rq_head;
    uint32_t rq_tail;
    uint32_t rq_count;
    uint32_t current_thread;
};

struct percpu *percpu_get(void);
struct percpu *percpu_get_cpu(uint32_t cpu_index);
uint32_t       percpu_cpu_count(void);
uint32_t       percpu_bsp_id(void);
int            percpu_is_bsp(void);

void percpu_init(void);
void percpu_register_cpu(uint32_t apic_id, uint32_t index);

#endif
