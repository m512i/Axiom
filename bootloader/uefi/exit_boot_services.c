typedef unsigned long long  UINT64;
typedef unsigned int        UINT32;
typedef unsigned short      UINT16;
typedef unsigned char       UINT8;
typedef unsigned long long  UINTN;
typedef void                VOID;
typedef UINTN               EFI_STATUS;
typedef VOID*               EFI_HANDLE;

#define EFI_SUCCESS             0
#define EFI_BUFFER_TOO_SMALL    0x8000000000000005ULL

typedef struct {
    UINT32  Type;
    UINT64  PhysicalStart;
    UINT64  VirtualStart;
    UINT64  NumberOfPages;
    UINT64  Attribute;
} EFI_MEMORY_DESCRIPTOR;

#define MAX_MMAP_SIZE   (16384)

static UINT8 mmap_buffer[MAX_MMAP_SIZE];

struct boot_info;

typedef struct EFI_SYSTEM_TABLE     EFI_SYSTEM_TABLE;
typedef struct EFI_BOOT_SERVICES    EFI_BOOT_SERVICES;

struct EFI_BOOT_SERVICES {
    UINT64  Hdr[3];
    VOID    *RaiseTPL;
    VOID    *RestoreTPL;

    EFI_STATUS (*AllocatePages)(UINTN Type, UINTN MemoryType,
                                UINTN Pages, UINT64 *Memory);
    EFI_STATUS (*FreePages)(UINT64 Memory, UINTN Pages);
    EFI_STATUS (*GetMemoryMap)(UINTN *MemoryMapSize, VOID *MemoryMap,
                               UINTN *MapKey, UINTN *DescriptorSize,
                               UINT32 *DescriptorVersion);
    EFI_STATUS (*AllocatePool)(UINTN PoolType, UINTN Size, VOID **Buffer);
    EFI_STATUS (*FreePool)(VOID *Buffer);

    VOID    *padding[20];
    EFI_STATUS (*ExitBootServices)(EFI_HANDLE ImageHandle, UINTN MapKey);
};

struct EFI_SYSTEM_TABLE {
    UINT64                  Hdr[3];
    VOID                    *FirmwareVendor;
    UINT32                  FirmwareRevision;
    UINT32                  _pad;
    EFI_HANDLE              ConsoleInHandle;
    VOID                    *ConIn;
    EFI_HANDLE              ConsoleOutHandle;
    VOID                    *ConOut;
    EFI_HANDLE              StandardErrorHandle;
    VOID                    *StdErr;
    VOID                    *RuntimeServices;
    EFI_BOOT_SERVICES       *BootServices;
    UINTN                   NumberOfTableEntries;
    VOID                    *ConfigurationTable;
};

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

EFI_STATUS exit_and_transfer(EFI_HANDLE ImageHandle,
                              EFI_SYSTEM_TABLE *SystemTable,
                              struct boot_info *info)
{
    EFI_BOOT_SERVICES *BS = SystemTable->BootServices;
    EFI_STATUS status;
    UINTN mmap_size;
    UINTN map_key;
    UINTN desc_size;
    UINT32 desc_version;
    int retries = 3;

    while (retries-- > 0) {

        mmap_size = MAX_MMAP_SIZE;
        status = BS->GetMemoryMap(&mmap_size, (VOID*)mmap_buffer,
                                   &map_key, &desc_size, &desc_version);
        if (status != EFI_SUCCESS) {
            continue;
        }

        info->memory_map_addr      = (UINT64)(UINTN)mmap_buffer;
        info->memory_map_size      = mmap_size;
        info->memory_map_desc_size = desc_size;

        status = BS->ExitBootServices(ImageHandle, map_key);
        if (status == EFI_SUCCESS) {

            return EFI_SUCCESS;
        }

    }

    return status;
}
