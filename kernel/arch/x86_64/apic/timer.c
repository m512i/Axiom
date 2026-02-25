#include <apic.h>
#include <types.h>
#include <printf.h>

#define LAPIC_TIMER_LVT     0x320
#define LAPIC_TIMER_INIT    0x380
#define LAPIC_TIMER_CURRENT 0x390
#define LAPIC_TIMER_DIV     0x3E0

#define TIMER_MASKED        0x00010000
#define TIMER_PERIODIC      0x00020000
#define TIMER_ONESHOT       0x00000000

#define TIMER_DIV_1         0x0B
#define TIMER_DIV_2         0x00
#define TIMER_DIV_4         0x01
#define TIMER_DIV_8         0x02
#define TIMER_DIV_16        0x03
#define TIMER_DIV_32        0x08
#define TIMER_DIV_64        0x09
#define TIMER_DIV_128       0x0A

#define PIT_CHANNEL0        0x40
#define PIT_COMMAND         0x43
#define PIT_FREQUENCY       1193182

#define TIMER_VECTOR        32

extern volatile uint32_t *lapic_base;

static inline uint32_t lapic_read(uint32_t reg)
{
    return ((volatile uint32_t *)lapic_base)[reg / 4];
}

static inline void lapic_write(uint32_t reg, uint32_t value)
{
    ((volatile uint32_t *)lapic_base)[reg / 4] = value;
}

static uint32_t ticks_per_ms = 0;
static uint64_t timer_ticks  = 0;

static inline void outb(uint16_t port, uint8_t val)
{
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t val;
    __asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

static void pit_wait_ms(uint32_t ms)
{
    uint32_t count = (PIT_FREQUENCY * ms) / 1000;
    if (count > 0xFFFF) count = 0xFFFF;

    outb(PIT_COMMAND, 0x30);             
    outb(PIT_CHANNEL0, (uint8_t)(count & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)((count >> 8) & 0xFF));

    while (1) {
        outb(PIT_COMMAND, 0xE2);         
        uint8_t status = inb(PIT_CHANNEL0);
        if (status & 0x80) break;         
    }
}

static void lapic_timer_calibrate(void)
{

    lapic_write(LAPIC_TIMER_DIV, TIMER_DIV_16);

    lapic_write(LAPIC_TIMER_INIT, 0xFFFFFFFF);

    pit_wait_ms(10);

    uint32_t elapsed = 0xFFFFFFFF - lapic_read(LAPIC_TIMER_CURRENT);

    lapic_write(LAPIC_TIMER_INIT, 0);

    ticks_per_ms = elapsed / 10;

    kprintf("LAPIC Timer: Calibrated at %u ticks/ms\n", ticks_per_ms);
}

void lapic_timer_handler(void *frame)
{
    (void)frame;
    timer_ticks++;

    extern void scheduler_tick(void);
    scheduler_tick();
}

void lapic_timer_init(uint32_t frequency_hz)
{

    lapic_timer_calibrate();

    if (ticks_per_ms == 0) {
        kprintf("LAPIC Timer: Calibration failed!\n");
        return;
    }

    uint32_t interval_ms = 1000 / frequency_hz;
    if (interval_ms == 0) interval_ms = 1;
    uint32_t initial_count = ticks_per_ms * interval_ms;

    lapic_write(LAPIC_TIMER_DIV, TIMER_DIV_16);
    lapic_write(LAPIC_TIMER_LVT, TIMER_VECTOR | TIMER_PERIODIC);
    lapic_write(LAPIC_TIMER_INIT, initial_count);

    extern void register_interrupt_handler(uint8_t vector, void *handler);
    register_interrupt_handler(TIMER_VECTOR, (void *)lapic_timer_handler);

    kprintf("LAPIC Timer: Started at %u Hz (count=%u)\n",
            frequency_hz, initial_count);
}

void lapic_timer_stop(void)
{
    lapic_write(LAPIC_TIMER_LVT, TIMER_MASKED);
    lapic_write(LAPIC_TIMER_INIT, 0);
}

uint64_t lapic_timer_get_ticks(void)
{
    return timer_ticks;
}
