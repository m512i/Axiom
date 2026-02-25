#include <ahci.h>
#include <types.h>
#include <string.h>

#define FIS_TYPE_H2D_REG    0x27
#define FIS_TYPE_D2H_REG    0x34
#define FIS_TYPE_DMA_SETUP  0x41
#define FIS_TYPE_PIO_SETUP  0x5F
#define FIS_TYPE_DATA       0x46

#define ATA_CMD_READ_DMA_EXT    0x25
#define ATA_CMD_WRITE_DMA_EXT   0x35
#define ATA_CMD_IDENTIFY        0xEC
#define ATA_CMD_FLUSH_CACHE_EXT 0xEA
#define ATA_CMD_SET_FEATURES    0xEF

struct fis_h2d_reg {
    uint8_t  fis_type;
    uint8_t  flags;
    uint8_t  command;
    uint8_t  feature_low;

    uint8_t  lba0;
    uint8_t  lba1;
    uint8_t  lba2;
    uint8_t  device;

    uint8_t  lba3;
    uint8_t  lba4;
    uint8_t  lba5;
    uint8_t  feature_high;

    uint16_t count;
    uint8_t  icc;
    uint8_t  control;

    uint32_t reserved;
} __attribute__((packed));

void fis_build_h2d(void *fis_buffer, uint8_t command, uint64_t lba,
                    uint16_t sector_count, uint8_t features)
{
    struct fis_h2d_reg *fis = (struct fis_h2d_reg *)fis_buffer;

    memset(fis, 0, sizeof(struct fis_h2d_reg));

    fis->fis_type    = FIS_TYPE_H2D_REG;
    fis->flags       = 0x80;
    fis->command     = command;
    fis->feature_low = features;

    fis->lba0 = (uint8_t)(lba & 0xFF);
    fis->lba1 = (uint8_t)((lba >> 8) & 0xFF);
    fis->lba2 = (uint8_t)((lba >> 16) & 0xFF);
    fis->lba3 = (uint8_t)((lba >> 24) & 0xFF);
    fis->lba4 = (uint8_t)((lba >> 32) & 0xFF);
    fis->lba5 = (uint8_t)((lba >> 40) & 0xFF);

    fis->device = 0x40;

    fis->count = sector_count;
}

void fis_build_read(void *fis_buffer, uint64_t lba, uint16_t sector_count)
{
    fis_build_h2d(fis_buffer, ATA_CMD_READ_DMA_EXT, lba, sector_count, 0);
}

void fis_build_write(void *fis_buffer, uint64_t lba, uint16_t sector_count)
{
    fis_build_h2d(fis_buffer, ATA_CMD_WRITE_DMA_EXT, lba, sector_count, 0);
}

void fis_build_identify(void *fis_buffer)
{
    fis_build_h2d(fis_buffer, ATA_CMD_IDENTIFY, 0, 0, 0);
}

void fis_build_flush(void *fis_buffer)
{
    fis_build_h2d(fis_buffer, ATA_CMD_FLUSH_CACHE_EXT, 0, 0, 0);
}

uint16_t fis_get_h2d_size_dwords(void)
{
    return sizeof(struct fis_h2d_reg) / 4;
}
