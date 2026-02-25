[BITS 16]

enable_a20:
    call check_a20
    test ax, ax
    jnz .a20_already_enabled

    call a20_bios
    call check_a20
    test ax, ax
    jnz .a20_done

    call a20_keyboard
    call check_a20
    test ax, ax
    jnz .a20_done

    call a20_fast
    call check_a20
    test ax, ax
    jnz .a20_done

    mov si, msg_a20_fail
    call print_string_16
    cli
    hlt

.a20_already_enabled:
.a20_done:
    ret

check_a20:
    pushf
    push ds
    push es
    push di
    push si

    xor ax, ax
    mov es, ax
    mov di, 0x0500

    mov ax, 0xFFFF
    mov ds, ax
    mov si, 0x0510

    mov al, [es:di]
    push ax
    mov al, [ds:si]
    push ax

    mov byte [es:di], 0x00
    mov byte [ds:si], 0xFF

    cmp byte [es:di], 0xFF

    pop ax
    mov [ds:si], al
    pop ax
    mov [es:di], al

    xor ax, ax
    je .a20_disabled
    mov ax, 1

.a20_disabled:
    pop si
    pop di
    pop es
    pop ds
    popf
    ret

a20_bios:
    mov ax, 0x2401
    int 0x15
    ret

a20_keyboard:
    cli

    call .wait_input
    mov al, 0xAD
    out 0x64, al

    call .wait_input
    mov al, 0xD0
    out 0x64, al
    call .wait_output
    in al, 0x60
    push ax

    call .wait_input
    mov al, 0xD1
    out 0x64, al
    call .wait_input
    pop ax
    or al, 2
    out 0x60, al

    call .wait_input
    mov al, 0xAE
    out 0x64, al
    call .wait_input

    sti
    ret

.wait_input:
    in al, 0x64
    test al, 2
    jnz .wait_input
    ret

.wait_output:
    in al, 0x64
    test al, 1
    jz .wait_output
    ret

a20_fast:
    in al, 0x92
    test al, 2
    jnz .already_set
    or al, 2
    and al, 0xFE
    out 0x92, al
.already_set:
    ret

msg_a20_fail: db "FATAL: Cannot enable A20 line!", 13, 10, 0
