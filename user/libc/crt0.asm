[BITS 64]

extern main

section .text
global _start

_start:

    xor rbp, rbp

    pop rdi
    pop rsi

    call main

    mov rdi, rax
    mov rax, 60
    syscall

    jmp $
