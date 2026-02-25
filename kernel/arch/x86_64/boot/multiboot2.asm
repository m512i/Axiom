[BITS 32]

MULTIBOOT2_MAGIC        equ 0xE85250D6
MULTIBOOT2_ARCH_X86     equ 0
MULTIBOOT2_HEADER_LEN   equ multiboot2_header_end - multiboot2_header_start
MULTIBOOT2_CHECKSUM     equ -(MULTIBOOT2_MAGIC + MULTIBOOT2_ARCH_X86 + MULTIBOOT2_HEADER_LEN)

section .multiboot2
align 8

multiboot2_header_start:
    dd MULTIBOOT2_MAGIC
    dd MULTIBOOT2_ARCH_X86
    dd MULTIBOOT2_HEADER_LEN
    dd MULTIBOOT2_CHECKSUM

align 8
tag_info_request:
    dw 1
    dw 0
    dd tag_info_request_end - tag_info_request
    dd 6
    dd 9
tag_info_request_end:

align 8
tag_module_align:
    dw 6
    dw 0
    dd 8

align 8
tag_end:
    dw 0
    dw 0
    dd 8

multiboot2_header_end:
