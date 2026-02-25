#include <apic.h>
#include <msr.h>
#include <types.h>
#include <printf.h>

#define LAPIC_ID            0x020
#define LAPIC_VERSION       0x030
#define LAPIC_TPR           0x080
#define LAPIC_APR           0x090
#define LAPIC_PPR           0x0A0
#define LAPIC_EOI           0x0B0
#define LAPIC_RRD           0x0C0
#define LAPIC_LDR           0x0D0
#define LAPIC_DFR           0x0E0
#define LAPIC_SVR           0x0F0
#define LAPIC_ISR_BASE      0x100
#define LAPIC_TMR_BASE      0x180
#define LAPIC_IRR_BASE      0x200
#define LAPIC_ESR           0x280
#define LAPIC_ICR_LOW       0x300
#define LAPIC_ICR_HIGH      0x310
#define LAPIC_TIMER_LVT     0x320
#define LAPIC_THERMAL_LVT   0x330
#define LAPIC_PERF_LVT      0x340
#define LAPIC_LINT0_LVT     0x350
#define LAPIC_LINT1_LVT     0x360
#define LAPIC_ERROR_LVT     0x370
#define LAPIC_TIMER_INIT    0x380
#define LAPIC_TIMER_CURRENT 0x390
#define LAPIC_TIMER_DIV     0x3E0

#define SVR_ENABLE          (1 << 8)
#define SPURIOUS_VECTOR     0xFF

#define TIMER_ONESHOT       0x00000000
#define TIMER_PERIODIC      0x00020000
#define TIMER_TSC_DEADLINE  0x00040000

#define ICR_FIXED           0x00000000
#define ICR_INIT            0x00000500
#define ICR_STARTUP         0x00000600
#define ICR_LEVEL_ASSERT    0x00004000
#define ICR_LEVEL_DEASSERT  0x00000000
#define ICR_DEST_ALL_EX     0x000C0000

volatile uint32_t *lapic_base = (volatile uint32_t *)0;

static inline uint32_t lapic_read(uint32_t reg)
{
    return lapic_base[reg / 4];          
}

static inline void lapic_write(uint32_t reg, uint32_t value)
{
    lapic_base[reg / 4] = value;
}

void lapic_eoi(void)
{
    lapic_write(LAPIC_EOI, 0);
}

uint32_t lapic_get_id(void)
{
    return (lapic_read(LAPIC_ID) >> 24) & 0xFF;
}

void lapic_send_ipi(uint8_t target_id, uint32_t vector)
{
    lapic_write(LAPIC_ICR_HIGH, (uint32_t)target_id << 24);
    lapic_write(LAPIC_ICR_LOW, vector | ICR_FIXED);

    while (lapic_read(LAPIC_ICR_LOW) & (1 << 12)) {
        __asm__ volatile ("pause");
    }
}

void lapic_send_init(uint8_t target_id)
{
    lapic_write(LAPIC_ICR_HIGH, (uint32_t)target_id << 24);
    lapic_write(LAPIC_ICR_LOW, ICR_INIT | ICR_LEVEL_ASSERT);

    while (lapic_read(LAPIC_ICR_LOW) & (1 << 12)) {
        __asm__ volatile ("pause");
    }
}

void lapic_send_startup(uint8_t target_id, uint8_t vector_page)
{
    lapic_write(LAPIC_ICR_HIGH, (uint32_t)target_id << 24);
    lapic_write(LAPIC_ICR_LOW, ICR_STARTUP | vector_page);

    while (lapic_read(LAPIC_ICR_LOW) & (1 << 12)) {
        __asm__ volatile ("pause");
    }
}

void lapic_init(uint64_t base_vaddr)
{
    lapic_base = (volatile uint32_t *)base_vaddr;

    uint32_t svr = lapic_read(LAPIC_SVR);
    svr |= SVR_ENABLE;
    svr = (svr & 0xFFFFFF00) | SPURIOUS_VECTOR;
    lapic_write(LAPIC_SVR, svr);

    lapic_write(LAPIC_TPR, 0);

    lapic_write(LAPIC_ESR, 0);           
    lapic_write(LAPIC_ESR, 0);

    lapic_write(LAPIC_TIMER_LVT, 0x10000);
    lapic_write(LAPIC_THERMAL_LVT, 0x10000);
    lapic_write(LAPIC_PERF_LVT, 0x10000);
    lapic_write(LAPIC_LINT0_LVT, 0x10000);
    lapic_write(LAPIC_LINT1_LVT, 0x10000);
    lapic_write(LAPIC_ERROR_LVT, 0x10000);

    lapic_eoi();

    kprintf("LAPIC: Initialized (ID=%u, base=%016lx)\n",
            lapic_get_id(), base_vaddr);
}
