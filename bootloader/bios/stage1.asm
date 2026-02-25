[BITS 16]
[ORG 0x7C00]

STAGE2_LOAD_ADDR    equ 0x7E00
STAGE2_SECTORS      equ 32
STAGE2_START_SECTOR equ 2

section .text
global _start

_start:

    cli

    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00

    sti

    mov [boot_drive], dl

    mov si, msg_booting
    call print_string

    call load_stage2

    jmp 0x0000:STAGE2_LOAD_ADDR

load_stage2:
    mov si, dap
    mov ah, 0x42
    mov dl, [boot_drive]
    int 0x13
    jc .disk_error
    ret

.disk_error:
    mov si, msg_disk_error
    call print_string
    jmp halt

print_string:
    pusha
.loop:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    mov bh, 0x00
    int 0x10
    jmp .loop
.done:
    popa
    ret

halt:
    cli
    hlt
    jmp halt

boot_drive: db 0

align 4
dap:
    db 0x10
    db 0
    dw STAGE2_SECTORS
    dw STAGE2_LOAD_ADDR
    dw 0x0000
    dd STAGE2_START_SECTOR
    dd 0

msg_booting:    db "Axiom OS Stage 1...", 13, 10, 0
msg_disk_error: db "Disk read error!", 13, 10, 0

times 510 - ($ - $$) db 0
dw 0xAA55
