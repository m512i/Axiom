#include <nvme.h>
#include <pci.h>
#include <mm.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define NVME_CAP        0x00
#define NVME_VS         0x08
#define NVME_INTMS      0x0C
#define NVME_INTMC      0x10
#define NVME_CC         0x14
#define NVME_CSTS       0x1C
#define NVME_AQA        0x24
#define NVME_ASQ        0x28
#define NVME_ACQ        0x30

#define NVME_SQnTDBL(n, stride) (0x1000 + (2 * (n) * (stride)))
#define NVME_CQnHDBL(n, stride) (0x1000 + ((2 * (n) + 1) * (stride)))

#define CC_EN           (1U << 0)
#define CC_CSS_NVM      (0U << 4)
#define CC_MPS_SHIFT    7
#define CC_AMS_RR       (0U << 11)
#define CC_SHN_NONE     (0U << 14)
#define CC_IOSQES_SHIFT 16
#define CC_IOCQES_SHIFT 20

#define CSTS_RDY        (1U << 0)
#define CSTS_CFS        (1U << 1)
#define CSTS_SHST_MASK  (3U << 2)

#define CAP_MQES(cap)   ((uint16_t)((cap) & 0xFFFF))
#define CAP_DSTRD(cap)  ((uint8_t)(((cap) >> 32) & 0x0F))
#define CAP_MPSMIN(cap) ((uint8_t)(((cap) >> 48) & 0x0F))
#define CAP_MPSMAX(cap) ((uint8_t)(((cap) >> 52) & 0x0F))

#define ADMIN_QUEUE_SIZE    64
#define IO_QUEUE_SIZE       256

struct nvme_controller {
    volatile uint8_t *mmio_base;
    uint64_t          cap;
    uint32_t          version;
    uint32_t          doorbell_stride;
    uint16_t          max_queue_entries;
    uint32_t          num_namespaces;
    uint64_t          namespace_size;
    uint16_t          sector_size;
};

static struct nvme_controller ctrl;

extern uint64_t vmm_map_mmio(uint64_t paddr, uint64_t size);
extern uint64_t pmm_alloc_frame(void);
extern void pmm_free_frame(uint64_t paddr);
extern int nvme_queue_register(uint16_t qid, uint16_t depth,
                                uint64_t sq_phys, uint64_t cq_phys);

static inline uint32_t nvme_read32(uint32_t offset)
{
    return *(volatile uint32_t *)(ctrl.mmio_base + offset);
}

static inline void nvme_write32(uint32_t offset, uint32_t value)
{
    *(volatile uint32_t *)(ctrl.mmio_base + offset) = value;
}

static inline uint64_t nvme_read64(uint32_t offset)
{
    uint32_t low  = nvme_read32(offset);
    uint32_t high = nvme_read32(offset + 4);
    return ((uint64_t)high << 32) | low;
}

static inline void nvme_write64(uint32_t offset, uint64_t value)
{
    nvme_write32(offset, (uint32_t)(value & 0xFFFFFFFF));
    nvme_write32(offset + 4, (uint32_t)(value >> 32));
}

static int nvme_wait_ready(int expected)
{
    uint32_t timeout = 5000000;

    while (timeout--) {
        uint32_t csts = nvme_read32(NVME_CSTS);

        if (csts & CSTS_CFS) {
            kprintf("NVMe: Controller fatal status!\n");
            return -1;
        }

        if (((csts & CSTS_RDY) != 0) == expected) {
            return 0;
        }

        __asm__ volatile ("pause");
    }

    kprintf("NVMe: Timeout waiting for ready=%d\n", expected);
    return -1;
}

static int nvme_disable(void)
{
    uint32_t cc = nvme_read32(NVME_CC);
    cc &= ~CC_EN;
    nvme_write32(NVME_CC, cc);

    return nvme_wait_ready(0);
}

static int nvme_enable(void)
{
    uint32_t cc = 0;

    cc |= CC_EN;
    cc |= CC_CSS_NVM;
    cc |= CC_AMS_RR;
    cc |= (0 << CC_MPS_SHIFT);
    cc |= (6 << CC_IOSQES_SHIFT);
    cc |= (4 << CC_IOCQES_SHIFT);

    nvme_write32(NVME_CC, cc);

    return nvme_wait_ready(1);
}

int nvme_init(uint64_t bar0_phys)
{

    uint64_t mmio_vaddr = vmm_map_mmio(bar0_phys, 0x4000);
    if (mmio_vaddr == 0) {
        kprintf("NVMe: Failed to map MMIO\n");
        return -1;
    }

    ctrl.mmio_base = (volatile uint8_t *)mmio_vaddr;

    ctrl.cap = nvme_read64(NVME_CAP);
    ctrl.version = nvme_read32(NVME_VS);
    ctrl.max_queue_entries = CAP_MQES(ctrl.cap) + 1;
    ctrl.doorbell_stride = 4 << CAP_DSTRD(ctrl.cap);

    kprintf("NVMe: Version %u.%u.%u, max queue entries=%u, stride=%u\n",
            (ctrl.version >> 16) & 0xFFFF,
            (ctrl.version >> 8) & 0xFF,
            ctrl.version & 0xFF,
            ctrl.max_queue_entries,
            ctrl.doorbell_stride);

    if (nvme_disable() != 0) {
        return -1;
    }

    uint64_t asq_phys = pmm_alloc_frame();
    if (asq_phys == 0) return -1;
    memset((void *)(asq_phys + 0xFFFFFFFF80000000ULL), 0, 4096);

    uint64_t acq_phys = pmm_alloc_frame();
    if (acq_phys == 0) return -1;
    memset((void *)(acq_phys + 0xFFFFFFFF80000000ULL), 0, 4096);

    uint32_t aqa = ((ADMIN_QUEUE_SIZE - 1) << 16) | (ADMIN_QUEUE_SIZE - 1);
    nvme_write32(NVME_AQA, aqa);

    nvme_write64(NVME_ASQ, asq_phys);
    nvme_write64(NVME_ACQ, acq_phys);

    if (nvme_queue_register(0, ADMIN_QUEUE_SIZE, asq_phys, acq_phys) < 0) {
        kprintf("NVMe: Failed to register admin queue\n");
        return -1;
    }

    if (nvme_enable() != 0) {
        return -1;
    }

    kprintf("NVMe: Controller initialized and ready\n");

    extern int nvme_admin_identify_full(struct nvme_controller *c);
    nvme_admin_identify_full(&ctrl);

    extern int nvme_admin_set_num_queues(uint16_t num_sq, uint16_t num_cq);
    extern int nvme_admin_create_io_queue_pair(uint16_t qid, uint16_t depth);
    nvme_admin_set_num_queues(1, 1);
    nvme_admin_create_io_queue_pair(1, IO_QUEUE_SIZE);

    return 0;
}

uint32_t nvme_get_sector_size(void)
{
    return ctrl.sector_size ? ctrl.sector_size : 512;
}

uint64_t nvme_get_namespace_size(void)
{
    return ctrl.namespace_size;
}

uint32_t nvme_get_doorbell_stride(void)
{
    return ctrl.doorbell_stride;
}

void nvme_ring_doorbell(uint32_t offset, uint16_t value)
{
    nvme_write32(offset, value);
}

volatile uint8_t *nvme_get_mmio_base(void)
{
    return ctrl.mmio_base;
}
