[BITS 64]

section .text

global paging_load_cr3
global paging_read_cr3
global paging_read_cr0
global paging_read_cr4

paging_load_cr3:
    mov cr3, rdi
    ret

paging_read_cr3:
    mov rax, cr3
    ret

paging_read_cr0:
    mov rax, cr0
    ret

paging_read_cr4:
    mov rax, cr4
    ret
