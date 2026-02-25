AP_LOAD_ADDR    equ 0x8000
AP_STACK_SIZE   equ 8192

OFF_GDT_DESC    equ 0x100
OFF_PML4        equ 0x200
OFF_STACK       equ 0x208
OFF_COUNTER     equ 0x210
OFF_AP_ENTRY    equ 0x218

section .text

global ap_trampoline_start
global ap_trampoline_end
global ap_trampoline_size

[BITS 16]
ap_trampoline_start:

ap_entry_16:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax

    lgdt [AP_LOAD_ADDR + OFF_GDT_DESC]

    mov eax, cr0
    or eax, 1
    mov cr0, eax

    jmp 0x08:(AP_LOAD_ADDR + (ap_entry_32 - ap_trampoline_start))

[BITS 32]

ap_entry_32:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov eax, cr4
    or eax, (1 << 5)
    mov cr4, eax

    mov eax, [AP_LOAD_ADDR + OFF_PML4]
    mov cr3, eax

    mov ecx, 0xC0000080
    rdmsr
    or eax, (1 << 8)
    wrmsr

    mov eax, cr0
    or eax, (1 << 31)
    mov cr0, eax

    jmp 0x18:(AP_LOAD_ADDR + (ap_entry_64 - ap_trampoline_start))

[BITS 64]

ap_entry_64:
    mov ax, 0x20
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov rsp, [AP_LOAD_ADDR + OFF_STACK]

    lock inc dword [AP_LOAD_ADDR + OFF_COUNTER]

    mov rax, [AP_LOAD_ADDR + OFF_AP_ENTRY]
    call rax

.ap_halt:
    cli
    hlt
    jmp .ap_halt

align 16
ap_gdt_start:
    dq 0x0000000000000000
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
    dq 0x00209A0000000000
    dq 0x0000920000000000
ap_gdt_end:

times OFF_GDT_DESC - ($ - ap_trampoline_start) db 0
ap_gdt_desc:
    dw ap_gdt_end - ap_gdt_start - 1
    dd AP_LOAD_ADDR + (ap_gdt_start - ap_trampoline_start)

times OFF_PML4 - ($ - ap_trampoline_start) db 0
ap_pml4_slot:   dq 0
ap_stack_slot:  dq 0
ap_counter:     dd 0
                dd 0
ap_entry_slot:  dq 0

ap_trampoline_end:

ap_trampoline_size: dq (ap_trampoline_end - ap_trampoline_start)
