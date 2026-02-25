ENTRY(_start32)

KERNEL_VMA = 0xFFFFFFFF80000000;
KERNEL_LMA = 0x100000;

SECTIONS
{

    . = KERNEL_LMA;

    .multiboot2 ALIGN(8) : AT(KERNEL_LMA)
    {
        KEEP(*(.multiboot2))
    }

    .boot32 ALIGN(16) : AT(ADDR(.boot32))
    {
        *(.boot32)
    }

    . = ALIGN(4096);
    _boot_page_tables = .;
    .boot_bss ALIGN(4096) (NOLOAD) : AT(ADDR(.boot_bss))
    {
        *(.boot_bss)
    }
    _boot_page_tables_end = .;

    . += KERNEL_VMA;

    .text ALIGN(4096) : AT(ADDR(.text) - KERNEL_VMA)
    {
        _text_start = .;
        *(.text)
        *(.text.*)
        _text_end = .;
    }

    .rodata ALIGN(4096) : AT(ADDR(.rodata) - KERNEL_VMA)
    {
        _rodata_start = .;
        *(.rodata)
        *(.rodata.*)
        _rodata_end = .;
    }

    .data ALIGN(4096) : AT(ADDR(.data) - KERNEL_VMA)
    {
        _data_start = .;
        *(.data)
        *(.data.*)
        _data_end = .;
    }

    .bss ALIGN(4096) : AT(ADDR(.bss) - KERNEL_VMA)
    {
        _bss_start = .;
        __bss_start = .;
        *(COMMON)
        *(.bss)
        *(.bss.*)
        *(.lbss)
        *(.lbss.*)
        _bss_end = .;
        __bss_end = .;
    }

    . = ALIGN(4096);
    _kernel_end = .;
    _kernel_physical_end = _kernel_end - KERNEL_VMA;
    _kernel_size = _kernel_end - (KERNEL_VMA + KERNEL_LMA);

    /DISCARD/ :
    {
        *(.comment)
        *(.note)
        *(.note.*)
        *(.eh_frame)
        *(.eh_frame_hdr)
    }
}
