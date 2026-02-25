[BITS 32]

KERNEL_ENTRY_ADDR   equ 0x100000

PML4_ADDR           equ 0x70000
PDPT_ADDR           equ 0x71000
PD_ADDR             equ 0x72000
PT_ADDR             equ 0x73000

EFER_MSR            equ 0xC0000080

long_mode_setup:

    call check_cpuid
    call check_long_mode

    call setup_page_tables

    mov eax, cr4
    or eax, (1 << 5)
    mov cr4, eax

    mov eax, PML4_ADDR
    mov cr3, eax

    mov ecx, EFER_MSR
    rdmsr
    or eax, (1 << 8)
    wrmsr

    mov eax, cr0
    or eax, (1 << 31)
    mov cr0, eax

    jmp GDT_KERNEL_CODE_64:long_mode_entry

check_cpuid:

    pushfd
    pop eax
    mov ecx, eax
    xor eax, (1 << 21)
    push eax
    popfd
    pushfd
    pop eax
    push ecx
    popfd

    cmp eax, ecx
    je .no_cpuid
    ret

.no_cpuid:
    mov esi, msg_no_cpuid
    call print_string_32
    cli
    hlt

check_long_mode:

    mov eax, 0x80000000
    cpuid
    cmp eax, 0x80000001
    jb .no_long_mode

    mov eax, 0x80000001
    cpuid
    test edx, (1 << 29)
    jz .no_long_mode
    ret

.no_long_mode:
    mov esi, msg_no_long_mode
    call print_string_32
    cli
    hlt

setup_page_tables:

    mov edi, PML4_ADDR
    xor eax, eax
    mov ecx, 4096
    rep stosd

    mov dword [PML4_ADDR], PDPT_ADDR | 0x03

    mov dword [PDPT_ADDR], PD_ADDR | 0x03

    mov dword [PD_ADDR], PT_ADDR | 0x03

    mov edi, PT_ADDR
    mov eax, 0x03
    mov ecx, 512

.fill_pt:
    mov [edi], eax
    add eax, 0x1000
    add edi, 8
    loop .fill_pt

    ret

print_string_32:
    push eax
    push edi
    mov edi, 0xB8000
    add edi, [.cursor_offset]

.loop:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0F
    mov [edi], ax
    add edi, 2
    jmp .loop

.done:
    sub edi, 0xB8000
    mov [.cursor_offset], edi
    pop edi
    pop eax
    ret

.cursor_offset: dd 0

[BITS 64]

long_mode_entry:

    mov ax, GDT_KERNEL_DATA_64
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov rsp, 0x90000

    mov rax, KERNEL_ENTRY_ADDR
    jmp rax

msg_no_cpuid:     db "FATAL: CPUID not supported!", 0
msg_no_long_mode: db "FATAL: Long Mode not supported!", 0
