#include <types.h>
#include <printf.h>

#define NVME_IRQ_VECTOR     48

static volatile uint32_t nvme_completion_pending = 0;
static volatile uint64_t nvme_irq_count = 0;
static int nvme_msi_enabled = 0;

extern void register_interrupt_handler(uint8_t vector, void *handler);
extern void lapic_eoi(void);
extern int  msi_enable(uint8_t bus, uint8_t dev, uint8_t func,
                       uint8_t vector, uint8_t dest);
extern int  msix_enable(uint8_t bus, uint8_t dev, uint8_t func,
                        uint16_t index, uint8_t vector, uint8_t dest);

static void nvme_irq_handler(void *frame)
{
    (void)frame;

    nvme_completion_pending = 1;
    nvme_irq_count++;

    lapic_eoi();
}

int nvme_irq_init(uint8_t bus, uint8_t dev, uint8_t func)
{

    register_interrupt_handler(NVME_IRQ_VECTOR, (void *)nvme_irq_handler);

    if (msix_enable(bus, dev, func, 0, NVME_IRQ_VECTOR, 0) == 0) {
        nvme_msi_enabled = 1;
        kprintf("NVMe: Using MSI-X interrupts (vector %d)\n", NVME_IRQ_VECTOR);
        return 0;
    }

    if (msi_enable(bus, dev, func, NVME_IRQ_VECTOR, 0) == 0) {
        nvme_msi_enabled = 1;
        kprintf("NVMe: Using MSI interrupts (vector %d)\n", NVME_IRQ_VECTOR);
        return 0;
    }

    kprintf("NVMe: MSI/MSI-X not available, using polling\n");
    return -1;
}

int nvme_irq_poll_hint(void)
{
    if (!nvme_msi_enabled) return 0;

    if (!nvme_completion_pending) {
        __asm__ volatile ("hlt");
    }

    if (nvme_completion_pending) {
        nvme_completion_pending = 0;
        return 1;
    }

    return 0;
}

int nvme_irq_is_enabled(void)
{
    return nvme_msi_enabled;
}

uint64_t nvme_irq_get_count(void)
{
    return nvme_irq_count;
}
