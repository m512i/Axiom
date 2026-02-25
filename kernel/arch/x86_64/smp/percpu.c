#include <percpu.h>
#include <types.h>
#include <printf.h>
#include <string.h>

static struct percpu cpus[MAX_CPUS];
static uint32_t cpu_count = 0;
static uint32_t bsp_apic_id = 0;

extern uint32_t lapic_get_id(void);

void percpu_init(void)
{
    memset(cpus, 0, sizeof(cpus));
    cpu_count = 0;
    bsp_apic_id = lapic_get_id();
}

void percpu_register_cpu(uint32_t apic_id, uint32_t index)
{
    if (index >= MAX_CPUS) return;
    cpus[index].apic_id = apic_id;
    cpus[index].cpu_index = index;
    cpus[index].online = 0;
    cpus[index].scheduler_ready = 0;
    cpus[index].rq_head = 0;
    cpus[index].rq_tail = 0;
    cpus[index].rq_count = 0;
    cpus[index].current_thread = 0;
    if (index >= cpu_count) cpu_count = index + 1;
}

struct percpu *percpu_get(void)
{
    uint32_t id = lapic_get_id();
    for (uint32_t i = 0; i < cpu_count; i++) {
        if (cpus[i].apic_id == id) return &cpus[i];
    }
    return &cpus[0];
}

struct percpu *percpu_get_cpu(uint32_t cpu_index)
{
    if (cpu_index >= cpu_count) return &cpus[0];
    return &cpus[cpu_index];
}

uint32_t percpu_cpu_count(void)  { return cpu_count; }
uint32_t percpu_bsp_id(void)    { return bsp_apic_id; }

int percpu_is_bsp(void)
{
    return lapic_get_id() == bsp_apic_id;
}
