#include <apic.h>
#include <types.h>
#include <printf.h>

#define IOAPIC_ID           0x00
#define IOAPIC_VER          0x01
#define IOAPIC_ARB          0x02
#define IOAPIC_REDTBL_BASE  0x10

#define IOAPIC_FIXED        0x00000000
#define IOAPIC_LOWEST_PRI   0x00000100
#define IOAPIC_SMI          0x00000200
#define IOAPIC_NMI          0x00000400
#define IOAPIC_INIT         0x00000500
#define IOAPIC_EXTINT       0x00000700
#define IOAPIC_PHYSICAL     0x00000000
#define IOAPIC_LOGICAL      0x00000800
#define IOAPIC_ACTIVE_HIGH  0x00000000
#define IOAPIC_ACTIVE_LOW   0x00002000
#define IOAPIC_EDGE         0x00000000
#define IOAPIC_LEVEL        0x00008000
#define IOAPIC_MASKED       0x00010000

static volatile uint32_t *ioapic_base = (volatile uint32_t *)0;
static uint32_t ioapic_max_entries = 0;

static uint32_t ioapic_read(uint32_t reg)
{
    ioapic_base[0] = reg;
    return ioapic_base[4];               
}

static void ioapic_write(uint32_t reg, uint32_t value)
{
    ioapic_base[0] = reg;
    ioapic_base[4] = value;
}

void ioapic_set_entry(uint8_t irq, uint64_t entry)
{
    uint32_t reg_low  = IOAPIC_REDTBL_BASE + irq * 2;
    uint32_t reg_high = IOAPIC_REDTBL_BASE + irq * 2 + 1;

    ioapic_write(reg_high, (uint32_t)(entry >> 32));
    ioapic_write(reg_low,  (uint32_t)(entry & 0xFFFFFFFF));
}

uint64_t ioapic_get_entry(uint8_t irq)
{
    uint32_t reg_low  = IOAPIC_REDTBL_BASE + irq * 2;
    uint32_t reg_high = IOAPIC_REDTBL_BASE + irq * 2 + 1;

    uint64_t low  = ioapic_read(reg_low);
    uint64_t high = ioapic_read(reg_high);

    return (high << 32) | low;
}

void ioapic_route_irq(uint8_t irq, uint8_t vector, uint8_t dest_apic_id,
                       int level_triggered, int active_low)
{
    uint64_t entry = 0;

    entry |= vector;
    entry |= IOAPIC_FIXED;
    entry |= IOAPIC_PHYSICAL;

    if (level_triggered) {
        entry |= IOAPIC_LEVEL;
    }
    if (active_low) {
        entry |= IOAPIC_ACTIVE_LOW;
    }

    entry |= ((uint64_t)dest_apic_id << 56);

    ioapic_set_entry(irq, entry);
}

void ioapic_mask_irq(uint8_t irq)
{
    uint64_t entry = ioapic_get_entry(irq);
    entry |= IOAPIC_MASKED;
    ioapic_set_entry(irq, entry);
}

void ioapic_unmask_irq(uint8_t irq)
{
    uint64_t entry = ioapic_get_entry(irq);
    entry &= ~((uint64_t)IOAPIC_MASKED);
    ioapic_set_entry(irq, entry);
}

void ioapic_init(uint64_t base_vaddr)
{
    ioapic_base = (volatile uint32_t *)base_vaddr;

    uint32_t ver = ioapic_read(IOAPIC_VER);
    ioapic_max_entries = ((ver >> 16) & 0xFF) + 1;

    uint32_t id = (ioapic_read(IOAPIC_ID) >> 24) & 0x0F;

    for (uint32_t i = 0; i < ioapic_max_entries; i++) {
        ioapic_set_entry(i, IOAPIC_MASKED | (32 + i));
    }

    kprintf("IO APIC: Initialized (ID=%u, entries=%u, version=%u)\n",
            id, ioapic_max_entries, ver & 0xFF);
}

uint32_t ioapic_get_max_entries(void)
{
    return ioapic_max_entries;
}
