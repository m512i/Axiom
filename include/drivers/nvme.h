#ifndef _AXIOM_NVME_H
#define _AXIOM_NVME_H

#include <types.h>

int      nvme_init(uint64_t bar0_phys);
uint32_t nvme_get_doorbell_stride(void);
void     nvme_ring_doorbell(uint32_t offset, uint16_t value);
volatile uint8_t *nvme_get_mmio_base(void);

int  nvme_queue_create(uint16_t qid, uint16_t depth);
int  nvme_queue_register(uint16_t qid, uint16_t depth,
                          uint64_t sq_phys, uint64_t cq_phys);
int  nvme_queue_get_phys(uint16_t qid, uint64_t *sq_phys, uint64_t *cq_phys);
int  nvme_queue_submit(uint16_t qid, uint32_t opcode, uint32_t nsid,
                        uint64_t prp1, uint64_t prp2,
                        uint32_t cdw10, uint32_t cdw11, uint32_t cdw12);
int  nvme_queue_poll(uint16_t qid, uint16_t *cid_out, uint32_t *result_out);
int  nvme_queue_wait(uint16_t qid, uint16_t expected_cid, uint32_t *result_out);

int  nvme_admin_identify(void);
int  nvme_admin_create_io_queues(uint16_t qid, uint16_t depth);
int  nvme_admin_create_io_queue_pair(uint16_t qid, uint16_t depth);
int  nvme_admin_set_num_queues(uint16_t num_sq, uint16_t num_cq);

uint32_t nvme_get_sector_size(void);
uint64_t nvme_get_namespace_size(void);

int  nvme_io_read(uint32_t nsid, uint64_t lba, uint16_t num_blocks, uint64_t buffer_phys);
int  nvme_io_write(uint32_t nsid, uint64_t lba, uint16_t num_blocks, uint64_t buffer_phys);
int  nvme_io_flush(uint32_t nsid);
int  nvme_io_read_sync(uint32_t nsid, uint64_t lba, uint16_t num_blocks, void *dest);
int  nvme_io_write_sync(uint32_t nsid, uint64_t lba, uint16_t num_blocks, const void *src);

uint64_t prp_build_list(uint64_t buffer_phys, uint64_t total_bytes);
void     prp_free_list(uint64_t list_phys, uint64_t num_pages);
uint64_t prp_count_list_pages(uint64_t num_data_pages);

#endif
