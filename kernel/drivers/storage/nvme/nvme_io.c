#include <nvme.h>
#include <types.h>
#include <printf.h>
#include <string.h>

#define KERNEL_VMA  0xFFFFFFFF80000000ULL
#define PAGE_SIZE   4096ULL

#define NVME_IO_FLUSH   0x00
#define NVME_IO_WRITE   0x01
#define NVME_IO_READ    0x02

#define DEFAULT_IO_QID  1

extern int nvme_queue_submit(uint16_t qid, uint32_t opcode, uint32_t nsid,
                              uint64_t prp1, uint64_t prp2,
                              uint32_t cdw10, uint32_t cdw11, uint32_t cdw12);
extern int nvme_queue_wait(uint16_t qid, uint16_t expected_cid, uint32_t *result);
extern uint64_t pmm_alloc_frame(void);
extern void pmm_free_frame(uint64_t paddr);
extern uint32_t nvme_get_sector_size(void);

int nvme_io_read(uint32_t nsid, uint64_t lba, uint16_t num_blocks,
                  uint64_t buffer_phys)
{

    uint32_t cdw10 = (uint32_t)(lba & 0xFFFFFFFF);

    uint32_t cdw11 = (uint32_t)(lba >> 32);

    uint32_t cdw12 = (num_blocks - 1) & 0xFFFF;

    uint64_t prp1 = buffer_phys;

    uint64_t prp2 = 0;
    uint64_t total_bytes = (uint64_t)num_blocks * 512;

    if (total_bytes > PAGE_SIZE) {

        prp2 = buffer_phys + PAGE_SIZE;

        if (total_bytes > 2 * PAGE_SIZE) {

            extern uint64_t prp_build_list(uint64_t buffer_phys,
                                            uint64_t total_bytes);
            prp2 = prp_build_list(buffer_phys + PAGE_SIZE,
                                   total_bytes - PAGE_SIZE);
        }
    }

    int cid = nvme_queue_submit(DEFAULT_IO_QID, NVME_IO_READ, nsid,
                                 prp1, prp2, cdw10, cdw11, cdw12);
    if (cid < 0) {
        kprintf("NVMe: Read submit failed (LBA=%lu, count=%u)\n",
                lba, num_blocks);
        return -1;
    }

    if (nvme_queue_wait(DEFAULT_IO_QID, (uint16_t)cid, (void *)0) != 0) {
        kprintf("NVMe: Read failed (LBA=%lu, count=%u)\n", lba, num_blocks);
        return -1;
    }

    return 0;
}

int nvme_io_write(uint32_t nsid, uint64_t lba, uint16_t num_blocks,
                   uint64_t buffer_phys)
{
    uint32_t cdw10 = (uint32_t)(lba & 0xFFFFFFFF);
    uint32_t cdw11 = (uint32_t)(lba >> 32);
    uint32_t cdw12 = (num_blocks - 1) & 0xFFFF;

    uint64_t prp1 = buffer_phys;
    uint64_t prp2 = 0;
    uint64_t total_bytes = (uint64_t)num_blocks * 512;

    if (total_bytes > PAGE_SIZE) {
        prp2 = buffer_phys + PAGE_SIZE;

        if (total_bytes > 2 * PAGE_SIZE) {
            extern uint64_t prp_build_list(uint64_t buffer_phys,
                                            uint64_t total_bytes);
            prp2 = prp_build_list(buffer_phys + PAGE_SIZE,
                                   total_bytes - PAGE_SIZE);
        }
    }

    int cid = nvme_queue_submit(DEFAULT_IO_QID, NVME_IO_WRITE, nsid,
                                 prp1, prp2, cdw10, cdw11, cdw12);
    if (cid < 0) {
        kprintf("NVMe: Write submit failed (LBA=%lu, count=%u)\n",
                lba, num_blocks);
        return -1;
    }

    if (nvme_queue_wait(DEFAULT_IO_QID, (uint16_t)cid, (void *)0) != 0) {
        kprintf("NVMe: Write failed (LBA=%lu, count=%u)\n", lba, num_blocks);
        return -1;
    }

    return 0;
}

int nvme_io_flush(uint32_t nsid)
{
    int cid = nvme_queue_submit(DEFAULT_IO_QID, NVME_IO_FLUSH, nsid,
                                 0, 0, 0, 0, 0);
    if (cid < 0) return -1;

    return nvme_queue_wait(DEFAULT_IO_QID, (uint16_t)cid, (void *)0);
}

int nvme_io_read_sync(uint32_t nsid, uint64_t lba, uint16_t num_blocks,
                       void *dest)
{
    uint32_t ss = nvme_get_sector_size();
    uint64_t total_bytes = (uint64_t)num_blocks * ss;

    uint64_t buf_phys = pmm_alloc_frame();
    if (buf_phys == 0) return -1;

    int ret = nvme_io_read(nsid, lba, num_blocks, buf_phys);
    if (ret == 0) {

        memcpy(dest, (void *)(buf_phys + KERNEL_VMA), total_bytes);
    }

    pmm_free_frame(buf_phys);
    return ret;
}

int nvme_io_write_sync(uint32_t nsid, uint64_t lba, uint16_t num_blocks,
                        const void *src)
{
    uint32_t ss = nvme_get_sector_size();
    uint64_t total_bytes = (uint64_t)num_blocks * ss;

    uint64_t buf_phys = pmm_alloc_frame();
    if (buf_phys == 0) return -1;

    memcpy((void *)(buf_phys + KERNEL_VMA), src, total_bytes);

    int ret = nvme_io_write(nsid, lba, num_blocks, buf_phys);

    pmm_free_frame(buf_phys);
    return ret;
}
