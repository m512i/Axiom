[BITS 64]

section .text

global context_switch
global thread_entry_trampoline

context_switch:

    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15

    mov [rdi], rsp

    mov rsp, rsi

    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp

    ret

thread_entry_trampoline:
    mov rdi, rbx
    call r12
    extern thread_exit
    call thread_exit
    hlt
