KERNEL_VMA      equ 0xFFFFFFFF80000000
KERNEL_LMA      equ 0x100000

PT_PRESENT      equ (1 << 0)
PT_WRITABLE     equ (1 << 1)
PT_HUGE         equ (1 << 7)

CR0_PG          equ (1 << 31)
CR0_PE          equ (1 << 0)
CR4_PAE         equ (1 << 5)

MSR_EFER        equ 0xC0000080
EFER_LME        equ (1 << 8)

[BITS 32]

section .boot32
global _start32

_start32:
    cli
    cld

    mov esi, ebx

    mov edi, boot_pml4
    xor eax, eax
    mov ecx, (4096 * 7) / 4
    rep stosd

    mov eax, boot_pdpt_low
    or  eax, (PT_PRESENT | PT_WRITABLE)
    mov [boot_pml4], eax

    mov eax, boot_pdpt_high
    or  eax, (PT_PRESENT | PT_WRITABLE)
    mov [boot_pml4 + 511 * 8], eax

    mov eax, boot_pd0
    or  eax, (PT_PRESENT | PT_WRITABLE)
    mov [boot_pdpt_low + 0 * 8], eax
    mov [boot_pdpt_high + 510 * 8], eax

    mov eax, boot_pd1
    or  eax, (PT_PRESENT | PT_WRITABLE)
    mov [boot_pdpt_low + 1 * 8], eax
    mov [boot_pdpt_high + 511 * 8], eax

    mov eax, boot_pd2
    or  eax, (PT_PRESENT | PT_WRITABLE)
    mov [boot_pdpt_low + 2 * 8], eax

    mov eax, boot_pd3
    or  eax, (PT_PRESENT | PT_WRITABLE)
    mov [boot_pdpt_low + 3 * 8], eax

    mov edi, boot_pd0
    mov eax, (PT_PRESENT | PT_WRITABLE | PT_HUGE)
    mov ecx, 512 * 4
.fill_pd:
    mov [edi], eax
    mov dword [edi + 4], 0
    add eax, 0x200000
    add edi, 8
    dec ecx
    jnz .fill_pd

    mov eax, cr4
    or  eax, CR4_PAE
    mov cr4, eax

    mov eax, boot_pml4
    mov cr3, eax

    mov ecx, MSR_EFER
    rdmsr
    or  eax, EFER_LME
    wrmsr

    mov eax, cr0
    or  eax, (CR0_PG | CR0_PE)
    mov cr0, eax

    lgdt [boot_gdt_ptr]
    jmp 0x08:_start64_low

align 16
boot_gdt:
    dq 0

    dq 0x00AF9A000000FFFF

    dq 0x00CF92000000FFFF
boot_gdt_ptr:
    dw boot_gdt_ptr - boot_gdt - 1
    dd boot_gdt

[BITS 64]

_start64_low:

    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov rax, _start64_high
    jmp rax

section .text
global _start64_high

extern kernel_main
extern stack_top

_start64_high:

    mov rsp, stack_top

    cld

    extern __bss_start
    extern __bss_end
    mov rdi, __bss_start
    mov rcx, __bss_end
    sub rcx, rdi
    shr rcx, 3
    xor rax, rax
    rep stosq

    mov edi, esi
    xor rsi, rsi

    call kernel_main

.hang:
    cli
    hlt
    jmp .hang

section .boot_bss
align 4096

global boot_pml4
global boot_pdpt_low
global boot_pdpt_high
global boot_pd0
global boot_pd1
global boot_pd2
global boot_pd3

boot_pml4:      resb 4096
boot_pdpt_low:  resb 4096
boot_pdpt_high: resb 4096
boot_pd0:       resb 4096
boot_pd1:       resb 4096
boot_pd2:       resb 4096
boot_pd3:       resb 4096
