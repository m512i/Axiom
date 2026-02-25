#include "boot_services.h"

typedef unsigned long long  UINT64;
typedef unsigned int        UINT32;
typedef unsigned short      UINT16;
typedef unsigned char       UINT8;
typedef unsigned long long  UINTN;
typedef long long           INTN;
typedef void                VOID;
typedef UINT16              CHAR16;
typedef UINTN               EFI_STATUS;
typedef VOID*               EFI_HANDLE;

#define EFI_SUCCESS         0
#define EFI_ERROR           0x8000000000000000ULL

typedef struct EFI_SYSTEM_TABLE     EFI_SYSTEM_TABLE;
typedef struct EFI_BOOT_SERVICES    EFI_BOOT_SERVICES;
typedef struct EFI_RUNTIME_SERVICES EFI_RUNTIME_SERVICES;

typedef struct {
    EFI_STATUS (*Reset)(VOID *This, UINT8 ExtendedVerification);
    EFI_STATUS (*OutputString)(VOID *This, CHAR16 *String);

} EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL;

struct EFI_SYSTEM_TABLE {
    UINT64                              Hdr[3];
    CHAR16                              *FirmwareVendor;
    UINT32                              FirmwareRevision;
    EFI_HANDLE                          ConsoleInHandle;
    VOID                                *ConIn;
    EFI_HANDLE                          ConsoleOutHandle;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL     *ConOut;
    EFI_HANDLE                          StandardErrorHandle;
    VOID                                *StdErr;
    EFI_RUNTIME_SERVICES                *RuntimeServices;
    EFI_BOOT_SERVICES                   *BootServices;
    UINTN                               NumberOfTableEntries;
    VOID                                *ConfigurationTable;
};

typedef void (*kernel_entry_t)(void *boot_info);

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

static struct boot_info g_boot_info;

EFI_STATUS efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_STATUS status;

    EFI_BOOT_SERVICES *BS = SystemTable->BootServices;
    EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *ConOut = SystemTable->ConOut;

    ConOut->OutputString(ConOut, u"Axiom OS UEFI Bootloader\r\n");
    ConOut->OutputString(ConOut, u"========================\r\n\r\n");

    ConOut->OutputString(ConOut, u"[1/5] Initializing boot services...\r\n");
    status = init_boot_services(SystemTable);
    if (status != EFI_SUCCESS) {
        ConOut->OutputString(ConOut, u"FATAL: Boot services init failed!\r\n");
        return status;
    }

    ConOut->OutputString(ConOut, u"[2/5] Setting up framebuffer...\r\n");
    status = setup_graphics(&g_boot_info);
    if (status != EFI_SUCCESS) {
        ConOut->OutputString(ConOut, u"WARNING: Framebuffer setup failed.\r\n");
    }

    ConOut->OutputString(ConOut, u"[3/5] Loading kernel...\r\n");
    kernel_entry_t kernel_entry = NULL;
    status = load_kernel(ImageHandle, &kernel_entry, &g_boot_info);
    if (status != EFI_SUCCESS) {
        ConOut->OutputString(ConOut, u"FATAL: Kernel load failed!\r\n");
        return status;
    }

    ConOut->OutputString(ConOut, u"[4/5] Locating ACPI tables...\r\n");
    status = find_rsdp(SystemTable, &g_boot_info);
    if (status != EFI_SUCCESS) {
        ConOut->OutputString(ConOut, u"WARNING: RSDP not found.\r\n");
    }

    ConOut->OutputString(ConOut, u"[5/5] Exiting boot services...\r\n");
    status = exit_and_transfer(ImageHandle, SystemTable, &g_boot_info);
    if (status != EFI_SUCCESS) {
        ConOut->OutputString(ConOut, u"FATAL: ExitBootServices failed!\r\n");
        return status;
    }

    kernel_entry(&g_boot_info);

    while (1) {
        __asm__ volatile ("hlt");
    }

    return EFI_SUCCESS;
}
