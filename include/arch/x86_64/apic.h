#ifndef _AXIOM_APIC_H
#define _AXIOM_APIC_H

#include <types.h>

void     lapic_init(uint64_t base_vaddr);
void     lapic_eoi(void);
uint32_t lapic_get_id(void);
void     lapic_send_ipi(uint8_t target_id, uint32_t vector);
void     lapic_send_init(uint8_t target_id);
void     lapic_send_startup(uint8_t target_id, uint8_t vector_page);

void     ioapic_init(uint64_t base_vaddr);
void     ioapic_set_entry(uint8_t irq, uint64_t entry);
uint64_t ioapic_get_entry(uint8_t irq);
void     ioapic_route_irq(uint8_t irq, uint8_t vector, uint8_t dest_apic_id,
                           int level_triggered, int active_low);
void     ioapic_mask_irq(uint8_t irq);
void     ioapic_unmask_irq(uint8_t irq);
uint32_t ioapic_get_max_entries(void);

void     lapic_timer_init(uint32_t frequency_hz);
void     lapic_timer_stop(void);
uint64_t lapic_timer_get_ticks(void);
void     lapic_timer_handler(void *frame);

void     pic_disable(void);
void     pic_remap(uint8_t offset1, uint8_t offset2);
void     pic_send_eoi(uint8_t irq);
uint16_t pic_get_isr(void);
uint16_t pic_get_irr(void);

#endif
