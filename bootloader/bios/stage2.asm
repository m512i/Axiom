[BITS 16]
[ORG 0x7E00]

KERNEL_LOAD_ADDR    equ 0x100000
KERNEL_START_SECTOR equ 64
KERNEL_SECTORS      equ 256

%include "bootloader/bios/a20_enable.asm"
%include "bootloader/bios/gdt_setup.asm"

section .text
global stage2_entry

stage2_entry:

    mov si, msg_stage2
    call print_string_16

    call enable_a20
    mov si, msg_a20_ok
    call print_string_16

    call detect_memory

    call load_kernel

    call enter_protected_mode

MMAP_ENTRIES_ADDR   equ 0x8000
MMAP_DATA_ADDR      equ 0x8004

detect_memory:
    pusha
    xor ebx, ebx
    mov di, MMAP_DATA_ADDR
    xor bp, bp

.e820_loop:
    mov eax, 0xE820
    mov ecx, 24
    mov edx, 0x534D4150
    int 0x15
    jc .e820_done

    cmp eax, 0x534D4150
    jne .e820_done

    mov eax, [di + 8]
    or eax, [di + 12]
    jz .skip_entry

    inc bp
    add di, 24

.skip_entry:
    test ebx, ebx
    jnz .e820_loop

.e820_done:
    mov [MMAP_ENTRIES_ADDR], bp
    popa
    ret

load_kernel:
    pusha
    mov si, msg_loading_kernel
    call print_string_16

    mov word [kernel_dap + 2], 0
    mov word [kernel_dap + 4], 64
    mov dword [kernel_dap + 8], KERNEL_START_SECTOR

    mov cx, KERNEL_SECTORS / 64
    mov ebx, KERNEL_LOAD_ADDR

.load_loop:
    push cx
    push ebx

    mov word [kernel_dap + 6], 0x9000
    mov word [kernel_dap + 8], 0x0000
    mov si, kernel_dap
    mov ah, 0x42
    mov dl, [0x7C00 + 510 - 2]

    mov dl, [boot_drive_s2]
    int 0x13
    jc .load_error

    pop ebx
    pop cx

    add dword [kernel_dap + 8], 64

    add ebx, 64 * 512

    loop .load_loop

    mov si, msg_kernel_loaded
    call print_string_16
    popa
    ret

.load_error:
    mov si, msg_load_error
    call print_string_16
    cli
    hlt

enter_protected_mode:
    cli

    lgdt [gdt_descriptor]

    mov eax, cr0
    or eax, 1
    mov cr0, eax

    jmp 0x08:protected_mode_entry

[BITS 32]

protected_mode_entry:

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    jmp long_mode_setup

%include "bootloader/bios/long_mode_transition.asm"

[BITS 16]
print_string_16:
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

boot_drive_s2: db 0x80

align 4
kernel_dap:
    db 0x10
    db 0
    dw 64
    dw 0x9000
    dw 0x0000
    dd KERNEL_START_SECTOR
    dd 0

msg_stage2:         db "Axiom OS Stage 2...", 13, 10, 0
msg_a20_ok:         db "A20 line enabled.", 13, 10, 0
msg_loading_kernel: db "Loading kernel...", 13, 10, 0
msg_kernel_loaded:  db "Kernel loaded.", 13, 10, 0
msg_load_error:     db "Kernel load error!", 13, 10, 0
