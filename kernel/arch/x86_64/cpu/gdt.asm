[BITS 64]

section .text
global gdt_flush
global tss_flush

gdt_flush:
    lgdt [rdi]

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    pop rdi
    push qword 0x08
    push rdi
    retfq

tss_flush:
    ltr di
    ret
