section .data

align 16
gdt_start:

gdt_null:
    dq 0x0000000000000000

gdt_kernel_code_32:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10011010b
    db 11001111b
    db 0x00

gdt_kernel_data_32:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 10010010b
    db 11001111b
    db 0x00

gdt_kernel_code_64:
    dw 0x0000
    dw 0x0000
    db 0x00
    db 10011010b
    db 00100000b
    db 0x00

gdt_kernel_data_64:
    dw 0x0000
    dw 0x0000
    db 0x00
    db 10010010b
    db 00000000b
    db 0x00

gdt_user_code_64:
    dw 0x0000
    dw 0x0000
    db 0x00
    db 11111010b
    db 00100000b
    db 0x00

gdt_user_data_64:
    dw 0x0000
    dw 0x0000
    db 0x00
    db 11110010b
    db 00000000b
    db 0x00

gdt_tss:
    dq 0x0000000000000000
    dq 0x0000000000000000

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

gdt_descriptor_64:
    dw gdt_end - gdt_start - 1
    dq gdt_start

GDT_KERNEL_CODE_32 equ 0x08
GDT_KERNEL_DATA_32 equ 0x10
GDT_KERNEL_CODE_64 equ 0x18
GDT_KERNEL_DATA_64 equ 0x20
GDT_USER_CODE_64   equ 0x28
GDT_USER_DATA_64   equ 0x30
GDT_TSS            equ 0x38
