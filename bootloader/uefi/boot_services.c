#include "boot_services.h"

typedef unsigned long long  UINT64;
typedef unsigned int        UINT32;
typedef unsigned short      UINT16;
typedef unsigned char       UINT8;
typedef unsigned long long  UINTN;
typedef void                VOID;
typedef UINT16              CHAR16;
typedef UINTN               EFI_STATUS;
typedef VOID*               EFI_HANDLE;

#define EFI_SUCCESS                 0
#define EFI_BUFFER_TOO_SMALL        0x8000000000000005ULL
#define EFI_OPEN_PROTOCOL_BY_HANDLE 0x00000001

#define EFI_LOADER_DATA             2
#define EFI_CONVENTIONAL_MEMORY     7

static const UINT8 EFI_GOP_GUID[] = {
    0xDE, 0xA9, 0x42, 0x90, 0xDC, 0x23, 0x38, 0x4A,
    0x96, 0xFB, 0x7A, 0xDE, 0xD0, 0x80, 0x51, 0x6A
};

static const UINT8 EFI_SFS_GUID[] = {
    0x22, 0x5B, 0x4E, 0x96, 0x59, 0x64, 0xD2, 0x11,
    0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B
};

static const UINT8 EFI_ACPI_20_GUID[] = {
    0xA5, 0xEB, 0x30, 0x83, 0x33, 0x40, 0xA1, 0xE7,
    0xBA, 0x6D, 0xE8, 0x4F, 0x01, 0x00, 0x00, 0x00
};

typedef struct EFI_SYSTEM_TABLE     EFI_SYSTEM_TABLE;
typedef struct EFI_BOOT_SERVICES    EFI_BOOT_SERVICES;

static EFI_SYSTEM_TABLE  *g_st  = (void*)0;
static EFI_BOOT_SERVICES *g_bs  = (void*)0;

struct boot_info {
    UINT64  framebuffer_addr;
    UINT32  framebuffer_width;
    UINT32  framebuffer_height;
    UINT32  framebuffer_pitch;
    UINT32  framebuffer_bpp;
    UINT64  memory_map_addr;
    UINT64  memory_map_size;
    UINT64  memory_map_desc_size;
    UINT64  kernel_physical_base;
    UINT64  kernel_virtual_base;
    UINT64  kernel_size;
    UINT64  rsdp_addr;
};

EFI_STATUS init_boot_services(EFI_SYSTEM_TABLE *SystemTable)
{
    if (!SystemTable || !SystemTable->BootServices) {
        return (EFI_STATUS)-1;
    }

    g_st = SystemTable;
    g_bs = SystemTable->BootServices;

    return EFI_SUCCESS;
}

EFI_STATUS setup_graphics(struct boot_info *info)
{

    info->framebuffer_addr   = 0;
    info->framebuffer_width  = 0;
    info->framebuffer_height = 0;
    info->framebuffer_pitch  = 0;
    info->framebuffer_bpp    = 0;

    return EFI_SUCCESS;
}

EFI_STATUS load_kernel(EFI_HANDLE ImageHandle, void **entry, struct boot_info *info)
{

    (void)ImageHandle;

    info->kernel_physical_base = 0x100000;
    info->kernel_virtual_base  = 0xFFFFFFFF80000000ULL;
    info->kernel_size          = 0;

    *entry = (void*)0x100000;

    return EFI_SUCCESS;
}

EFI_STATUS find_rsdp(EFI_SYSTEM_TABLE *SystemTable, struct boot_info *info)
{

    info->rsdp_addr = 0;

    if (!SystemTable || !SystemTable->ConfigurationTable) {
        return (EFI_STATUS)-1;
    }

    return EFI_SUCCESS;
}
