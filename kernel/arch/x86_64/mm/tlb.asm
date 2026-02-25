[BITS 64]

section .text

global tlb_invalidate_page
global tlb_flush_all
global tlb_flush_range

tlb_invalidate_page:
    invlpg [rdi]
    ret

tlb_flush_all:
    mov rax, cr3
    mov cr3, rax
    ret

tlb_flush_range:
    test rsi, rsi
    jz .done

    cmp rsi, 32
    ja tlb_flush_all

.loop:
    invlpg [rdi]
    add rdi, 4096
    dec rsi
    jnz .loop

.done:
    ret
