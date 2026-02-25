#include <apic.h>
#include <percpu.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define AP_TRAMPOLINE_ADDR  0x8000
#define AP_PML4_SLOT        0x8200
#define AP_STACK_SLOT       0x8208
#define AP_COUNTER_SLOT     0x8210
#define AP_ENTRY_SLOT       0x8218

#define AP_STACK_PAGES      4
#define AP_STACK_SIZE       (AP_STACK_PAGES * 4096)

extern uint8_t ap_trampoline_start[];
extern uint8_t ap_trampoline_end[];

extern void     lapic_send_init(uint8_t target_id);
extern void     lapic_send_startup(uint8_t target_id, uint8_t vector_page);
extern uint32_t lapic_get_id(void);
extern uint64_t pmm_alloc_frame(void);
extern uint64_t pmm_alloc_frames(uint64_t count);
extern void     lapic_timer_init(uint32_t frequency_hz);

extern volatile uint32_t *lapic_base;

static volatile uint32_t *ap_counter = (volatile uint32_t *)AP_COUNTER_SLOT;

static void delay_us(uint64_t us)
{
    volatile uint64_t count = us * 1000;
    while (count--) {
        __asm__ volatile ("pause");
    }
}

void ap_main(void)
{

    uint64_t base = (uint64_t)lapic_base;
    volatile uint32_t *lb = (volatile uint32_t *)base;
    uint32_t svr = lb[0x0F0 / 4];
    svr |= (1 << 8);
    svr = (svr & 0xFFFFFF00) | 0xFF;
    lb[0x0F0 / 4] = svr;
    lb[0x080 / 4] = 0;
    lb[0x0B0 / 4] = 0;

    uint32_t id = lapic_get_id();

    struct percpu *me = percpu_get();
    me->online = 1;

    kprintf("  AP %u online (CPU %u)\n", id, me->cpu_index);

    me->scheduler_ready = 0;

    while (1) {
        __asm__ volatile ("hlt");
    }
}

static int smp_boot_ap(uint8_t apic_id, uint64_t stack_top)
{
    *(volatile uint64_t *)AP_STACK_SLOT = stack_top;

    uint32_t prev_count = *ap_counter;

    lapic_send_init(apic_id);
    delay_us(10000);

    lapic_send_startup(apic_id, AP_TRAMPOLINE_ADDR >> 12);
    delay_us(200);

    if (*ap_counter > prev_count) return 0;

    lapic_send_startup(apic_id, AP_TRAMPOLINE_ADDR >> 12);
    delay_us(200);

    for (int i = 0; i < 100; i++) {
        if (*ap_counter > prev_count) return 0;
        delay_us(1000);
    }

    return -1;
}

void smp_init(uint8_t *apic_ids, uint32_t num_cpus)
{
    uint32_t bsp_id = lapic_get_id();

    kprintf("SMP: BSP APIC ID = %u, %u CPUs detected\n", bsp_id, num_cpus);

    if (num_cpus > MAX_CPUS) num_cpus = MAX_CPUS;

    percpu_init();

    for (uint32_t i = 0; i < num_cpus; i++) {
        percpu_register_cpu(apic_ids[i], i);
    }

    struct percpu *bsp = percpu_get();
    bsp->online = 1;
    bsp->scheduler_ready = 1;

    uint64_t trampoline_size = (uint64_t)(ap_trampoline_end - ap_trampoline_start);
    memcpy((void *)AP_TRAMPOLINE_ADDR, ap_trampoline_start, trampoline_size);

    extern uint64_t paging_read_cr3(void);
    *(volatile uint64_t *)AP_PML4_SLOT = paging_read_cr3();

    *(volatile uint64_t *)AP_ENTRY_SLOT = (uint64_t)ap_main;

    *ap_counter = 0;

    uint32_t booted = 0;
    for (uint32_t i = 0; i < num_cpus; i++) {
        struct percpu *cpu = percpu_get_cpu(i);
        if (cpu->apic_id == bsp_id) continue;

        uint64_t stack_phys = pmm_alloc_frames(AP_STACK_PAGES);
        if (stack_phys == 0) {
            kprintf("SMP: Failed to allocate stack for AP %u\n", cpu->apic_id);
            continue;
        }
        cpu->stack_top = stack_phys + AP_STACK_SIZE;

        kprintf("SMP: Booting AP %u...\n", cpu->apic_id);

        if (smp_boot_ap(cpu->apic_id, cpu->stack_top) == 0) {
            booted++;
        } else {
            kprintf("SMP: AP %u failed to start\n", cpu->apic_id);
        }
    }

    kprintf("SMP: %u/%u APs booted successfully\n", booted, num_cpus - 1);
}

uint32_t smp_get_cpu_count(void) { return percpu_cpu_count(); }
uint32_t smp_get_bsp_id(void)   { return percpu_bsp_id(); }

int smp_is_bsp(void)
{
    return percpu_is_bsp();
}
