#include <nvme.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define KERNEL_VMA  0xFFFFFFFF80000000ULL

#define NVME_ADMIN_DELETE_SQ    0x00
#define NVME_ADMIN_CREATE_SQ    0x01
#define NVME_ADMIN_DELETE_CQ    0x04
#define NVME_ADMIN_CREATE_CQ    0x05
#define NVME_ADMIN_IDENTIFY     0x06
#define NVME_ADMIN_ABORT        0x08
#define NVME_ADMIN_SET_FEATURES 0x09
#define NVME_ADMIN_GET_FEATURES 0x0A

#define IDENTIFY_CNS_NAMESPACE  0x00
#define IDENTIFY_CNS_CONTROLLER 0x01
#define IDENTIFY_CNS_NS_LIST    0x02

#define FEATURE_NUM_QUEUES      0x07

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

extern uint64_t pmm_alloc_frame(void);
extern void pmm_free_frame(uint64_t paddr);
extern int nvme_queue_submit(uint16_t qid, uint32_t opcode, uint32_t nsid,
                              uint64_t prp1, uint64_t prp2,
                              uint32_t cdw10, uint32_t cdw11, uint32_t cdw12);
extern int nvme_queue_wait(uint16_t qid, uint16_t expected_cid, uint32_t *result);
extern int nvme_queue_create(uint16_t qid, uint16_t depth);
extern int nvme_queue_get_phys(uint16_t qid, uint64_t *sq_phys, uint64_t *cq_phys);

struct nvme_id_ctrl {
    uint16_t vid;
    uint16_t ssvid;
    char     sn[20];
    char     mn[40];
    char     fr[8];
    uint8_t  rab;
    uint8_t  ieee[3];
    uint8_t  cmic;
    uint8_t  mdts;
    uint16_t cntlid;
    uint32_t ver;

} __attribute__((packed));

struct nvme_id_ns {
    uint64_t nsze;
    uint64_t ncap;
    uint64_t nuse;
    uint8_t  nsfeat;
    uint8_t  nlbaf;
    uint8_t  flbas;

    uint8_t  reserved[101];
    uint32_t lbaf[16];
} __attribute__((packed));

int nvme_admin_identify(void)
{
    return 0;
}

int nvme_admin_identify_full(struct nvme_controller *c)
{
    uint64_t id_phys = pmm_alloc_frame();
    if (id_phys == 0) {
        kprintf("NVMe: Failed to allocate identify buffer\n");
        return -1;
    }

    void *id_virt = (void *)(id_phys + KERNEL_VMA);
    memset(id_virt, 0, 4096);

    int cid = nvme_queue_submit(0, NVME_ADMIN_IDENTIFY, 0,
                                 id_phys, 0,
                                 IDENTIFY_CNS_CONTROLLER, 0, 0);
    if (cid < 0) { pmm_free_frame(id_phys); return -1; }
    if (nvme_queue_wait(0, (uint16_t)cid, (void *)0) != 0) {
        pmm_free_frame(id_phys); return -1;
    }

    struct nvme_id_ctrl *ctrl_id = (struct nvme_id_ctrl *)id_virt;
    char sn[21], mn[41];
    memcpy(sn, ctrl_id->sn, 20); sn[20] = '\0';
    memcpy(mn, ctrl_id->mn, 40); mn[40] = '\0';

    kprintf("NVMe: Controller: %s\n", mn);
    kprintf("NVMe: Serial: %s\n", sn);
    kprintf("NVMe: MDTS: %u\n", ctrl_id->mdts);

    memset(id_virt, 0, 4096);
    cid = nvme_queue_submit(0, NVME_ADMIN_IDENTIFY, 1,
                             id_phys, 0,
                             IDENTIFY_CNS_NAMESPACE, 0, 0);
    if (cid < 0) { pmm_free_frame(id_phys); return -1; }
    if (nvme_queue_wait(0, (uint16_t)cid, (void *)0) != 0) {
        pmm_free_frame(id_phys); return -1;
    }

    struct nvme_id_ns *ns_id = (struct nvme_id_ns *)id_virt;
    uint8_t flbas_index = ns_id->flbas & 0x0F;
    uint32_t lbaf = ns_id->lbaf[flbas_index];
    uint8_t lba_ds = (lbaf >> 16) & 0xFF;
    uint32_t sector_size = (lba_ds >= 9) ? (1U << lba_ds) : 512;

    c->namespace_size = ns_id->nsze;
    c->sector_size = (uint16_t)sector_size;
    c->num_namespaces = 1;

    kprintf("NVMe: Namespace 1: %lu sectors, %u bytes/sector (%lu MB)\n",
            ns_id->nsze, sector_size,
            (ns_id->nsze * sector_size) / (1024 * 1024));

    pmm_free_frame(id_phys);
    return 0;
}

int nvme_admin_create_io_queues(uint16_t qid, uint16_t depth)
{
    return nvme_admin_create_io_queue_pair(qid, depth);
}

int nvme_admin_create_io_queue_pair(uint16_t qid, uint16_t depth)
{

    int ret = nvme_queue_create(qid, depth);
    if (ret < 0) {
        kprintf("NVMe: Failed to allocate IO queue %u\n", qid);
        return -1;
    }

    uint64_t sq_phys = 0, cq_phys = 0;
    nvme_queue_get_phys(qid, &sq_phys, &cq_phys);

    uint32_t cq_cdw10 = ((uint32_t)(depth - 1) << 16) | qid;
    uint32_t cq_cdw11 = 0x0001;

    int cid = nvme_queue_submit(0, NVME_ADMIN_CREATE_CQ, 0,
                                 cq_phys, 0,
                                 cq_cdw10, cq_cdw11, 0);
    if (cid < 0) {
        kprintf("NVMe: Failed to submit Create IO CQ %u\n", qid);
        return -1;
    }
    if (nvme_queue_wait(0, (uint16_t)cid, (void *)0) != 0) {
        kprintf("NVMe: Create IO CQ %u failed\n", qid);
        return -1;
    }

    uint32_t sq_cdw10 = ((uint32_t)(depth - 1) << 16) | qid;
    uint32_t sq_cdw11 = ((uint32_t)qid << 16) | 0x0001;

    cid = nvme_queue_submit(0, NVME_ADMIN_CREATE_SQ, 0,
                             sq_phys, 0,
                             sq_cdw10, sq_cdw11, 0);
    if (cid < 0) {
        kprintf("NVMe: Failed to submit Create IO SQ %u\n", qid);
        return -1;
    }
    if (nvme_queue_wait(0, (uint16_t)cid, (void *)0) != 0) {
        kprintf("NVMe: Create IO SQ %u failed\n", qid);
        return -1;
    }

    kprintf("NVMe: IO Queue pair %u created (depth=%u)\n", qid, depth);
    return 0;
}

int nvme_admin_set_num_queues(uint16_t num_sq, uint16_t num_cq)
{
    uint32_t cdw11 = ((uint32_t)(num_cq - 1) << 16) | (num_sq - 1);

    int cid = nvme_queue_submit(0, NVME_ADMIN_SET_FEATURES, 0,
                                 0, 0,
                                 FEATURE_NUM_QUEUES, cdw11, 0);
    if (cid < 0) return -1;

    uint32_t result;
    if (nvme_queue_wait(0, (uint16_t)cid, &result) != 0) {
        return -1;
    }

    uint16_t allocated_sq = (result & 0xFFFF) + 1;
    uint16_t allocated_cq = ((result >> 16) & 0xFFFF) + 1;

    kprintf("NVMe: Allocated %u SQ, %u CQ\n", allocated_sq, allocated_cq);
    return 0;
}
