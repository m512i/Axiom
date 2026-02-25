#include <nvme.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define PAGE_SIZE   4096ULL
#define KERNEL_VMA  0xFFFFFFFF80000000ULL

struct nvme_sqe {
    uint32_t cdw0;
    uint32_t nsid;
    uint64_t reserved;
    uint64_t mptr;
    uint64_t prp1;
    uint64_t prp2;
    uint32_t cdw10;
    uint32_t cdw11;
    uint32_t cdw12;
    uint32_t cdw13;
    uint32_t cdw14;
    uint32_t cdw15;
} __attribute__((packed));

struct nvme_cqe {
    uint32_t result;
    uint32_t reserved;
    uint16_t sq_head;
    uint16_t sq_id;
    uint16_t cid;
    uint16_t status;
} __attribute__((packed));

struct nvme_queue {
    volatile struct nvme_sqe *sq;
    volatile struct nvme_cqe *cq;
    uint64_t sq_phys;
    uint64_t cq_phys;
    uint16_t sq_tail;
    uint16_t cq_head;
    uint16_t depth;
    uint16_t qid;
    uint8_t  cq_phase;
    uint16_t cid_counter;
    uint32_t sq_doorbell_offset;
    uint32_t cq_doorbell_offset;
};

#define MAX_QUEUES          16
#define MAX_STASHED_CQES    16

struct stashed_cqe {
    uint16_t qid;
    uint16_t cid;
    uint32_t result;
    int      valid;
};

static struct nvme_queue queues[MAX_QUEUES];
static uint32_t num_queues = 0;
static struct stashed_cqe cqe_stash[MAX_STASHED_CQES];

extern uint64_t pmm_alloc_frame(void);
extern uint64_t pmm_alloc_frames(uint64_t count);
extern void pmm_free_frame(uint64_t paddr);
extern void pmm_free_frames(uint64_t paddr, uint64_t count);
extern void nvme_ring_doorbell(uint32_t offset, uint16_t value);
extern uint32_t nvme_get_doorbell_stride(void);

int nvme_queue_register(uint16_t qid, uint16_t depth,
                         uint64_t sq_phys, uint64_t cq_phys)
{
    if (num_queues >= MAX_QUEUES || depth == 0) return -1;

    struct nvme_queue *q = &queues[num_queues];

    q->sq_phys = sq_phys;
    q->cq_phys = cq_phys;
    q->sq = (volatile struct nvme_sqe *)(sq_phys + KERNEL_VMA);
    q->cq = (volatile struct nvme_cqe *)(cq_phys + KERNEL_VMA);

    q->sq_tail     = 0;
    q->cq_head     = 0;
    q->depth       = depth;
    q->qid         = qid;
    q->cq_phase    = 1;
    q->cid_counter = 0;

    uint32_t stride = nvme_get_doorbell_stride();
    q->sq_doorbell_offset = 0x1000 + (2 * qid * stride);
    q->cq_doorbell_offset = 0x1000 + ((2 * qid + 1) * stride);

    num_queues++;
    return (int)qid;
}

int nvme_queue_get_phys(uint16_t qid, uint64_t *sq_phys_out, uint64_t *cq_phys_out)
{
    for (uint32_t i = 0; i < num_queues; i++) {
        if (queues[i].qid == qid) {
            if (sq_phys_out) *sq_phys_out = queues[i].sq_phys;
            if (cq_phys_out) *cq_phys_out = queues[i].cq_phys;
            return 0;
        }
    }
    return -1;
}

int nvme_queue_create(uint16_t qid, uint16_t depth)
{
    if (num_queues >= MAX_QUEUES || depth == 0) {
        return -1;
    }

    struct nvme_queue *q = &queues[num_queues];

    uint64_t sq_size = (uint64_t)depth * sizeof(struct nvme_sqe);
    uint64_t cq_size = (uint64_t)depth * sizeof(struct nvme_cqe);
    uint64_t sq_pages = (sq_size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint64_t cq_pages = (cq_size + PAGE_SIZE - 1) / PAGE_SIZE;

    q->sq_phys = (sq_pages == 1) ? pmm_alloc_frame() : pmm_alloc_frames(sq_pages);
    if (q->sq_phys == 0) return -1;
    q->sq = (volatile struct nvme_sqe *)(q->sq_phys + KERNEL_VMA);
    memset((void *)q->sq, 0, sq_size);

    q->cq_phys = (cq_pages == 1) ? pmm_alloc_frame() : pmm_alloc_frames(cq_pages);
    if (q->cq_phys == 0) {

        if (sq_pages == 1)
            pmm_free_frame(q->sq_phys);
        else
            pmm_free_frames(q->sq_phys, sq_pages);
        return -1;
    }
    q->cq = (volatile struct nvme_cqe *)(q->cq_phys + KERNEL_VMA);
    memset((void *)q->cq, 0, cq_size);

    q->sq_tail     = 0;
    q->cq_head     = 0;
    q->depth       = depth;
    q->qid         = qid;
    q->cq_phase    = 1;
    q->cid_counter = 0;

    uint32_t stride = nvme_get_doorbell_stride();
    q->sq_doorbell_offset = 0x1000 + (2 * qid * stride);
    q->cq_doorbell_offset = 0x1000 + ((2 * qid + 1) * stride);

    num_queues++;

    return (int)qid;
}

int nvme_queue_submit(uint16_t qid, uint32_t opcode, uint32_t nsid,
                       uint64_t prp1, uint64_t prp2,
                       uint32_t cdw10, uint32_t cdw11, uint32_t cdw12)
{
    struct nvme_queue *q = (struct nvme_queue *)0;

    for (uint32_t i = 0; i < num_queues; i++) {
        if (queues[i].qid == qid) {
            q = &queues[i];
            break;
        }
    }
    if (!q) return -1;

    uint16_t tail = q->sq_tail;
    volatile struct nvme_sqe *sqe = &q->sq[tail];

    uint16_t cid = q->cid_counter++;

    sqe->cdw0  = (opcode & 0xFF) | ((uint32_t)cid << 16);
    sqe->nsid  = nsid;
    sqe->reserved = 0;
    sqe->mptr  = 0;
    sqe->prp1  = prp1;
    sqe->prp2  = prp2;
    sqe->cdw10 = cdw10;
    sqe->cdw11 = cdw11;
    sqe->cdw12 = cdw12;
    sqe->cdw13 = 0;
    sqe->cdw14 = 0;
    sqe->cdw15 = 0;

    q->sq_tail = (tail + 1) % q->depth;

    nvme_ring_doorbell(q->sq_doorbell_offset, q->sq_tail);

    return (int)cid;
}

int nvme_queue_poll(uint16_t qid, uint16_t *cid_out, uint32_t *result_out)
{
    struct nvme_queue *q = (struct nvme_queue *)0;

    for (uint32_t i = 0; i < num_queues; i++) {
        if (queues[i].qid == qid) {
            q = &queues[i];
            break;
        }
    }
    if (!q) return -1;

    volatile struct nvme_cqe *cqe = &q->cq[q->cq_head];

    uint8_t phase = cqe->status & 1;
    if (phase != q->cq_phase) {
        return -1;
    }

    if (cid_out)    *cid_out    = cqe->cid;
    if (result_out) *result_out = cqe->result;

    uint16_t status_code = (cqe->status >> 1) & 0x7FFF;
    if (status_code != 0) {
        kprintf("NVMe: Command %u failed (status=%04x)\n", cqe->cid, status_code);
    }

    q->cq_head++;
    if (q->cq_head >= q->depth) {
        q->cq_head = 0;
        q->cq_phase ^= 1;
    }

    nvme_ring_doorbell(q->cq_doorbell_offset, q->cq_head);

    return (status_code == 0) ? 0 : -1;
}

extern int nvme_irq_is_enabled(void);
extern int nvme_irq_poll_hint(void);

int nvme_queue_wait(uint16_t qid, uint16_t expected_cid, uint32_t *result_out)
{
    uint32_t timeout = 5000000;

    for (int i = 0; i < MAX_STASHED_CQES; i++) {
        if (cqe_stash[i].valid && cqe_stash[i].qid == qid &&
            cqe_stash[i].cid == expected_cid) {
            if (result_out) *result_out = cqe_stash[i].result;
            cqe_stash[i].valid = 0;
            return 0;
        }
    }

    int use_irq = nvme_irq_is_enabled();

    while (timeout--) {
        uint16_t cid;
        uint32_t result;

        if (nvme_queue_poll(qid, &cid, &result) == 0) {
            if (cid == expected_cid) {
                if (result_out) *result_out = result;
                return 0;
            }

            for (int i = 0; i < MAX_STASHED_CQES; i++) {
                if (!cqe_stash[i].valid) {
                    cqe_stash[i].qid    = qid;
                    cqe_stash[i].cid    = cid;
                    cqe_stash[i].result = result;
                    cqe_stash[i].valid  = 1;
                    break;
                }
            }
        }

        if (use_irq) {
            nvme_irq_poll_hint();
        } else {
            __asm__ volatile ("pause");
        }
    }

    kprintf("NVMe: Timeout waiting for CID %u on queue %u\n", expected_cid, qid);
    return -1;
}
