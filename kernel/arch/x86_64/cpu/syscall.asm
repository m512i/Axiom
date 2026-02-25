[BITS 64]

extern syscall_dispatch

section .data
align 16

global syscall_kernel_rsp
syscall_kernel_rsp: dq 0

syscall_user_rsp: dq 0
syscall_user_rip: dq 0

section .text
global syscall_entry
global return_to_usermode

syscall_entry:

    mov [rel syscall_user_rsp], rsp
    mov [rel syscall_user_rip], rcx
    mov rsp, [rel syscall_kernel_rsp]

    push qword 0x1B
    push qword [rel syscall_user_rsp]
    push r11
    push qword 0x23
    push rcx

    push rax
    push rdi
    push rsi
    push rdx
    push r10
    push r8
    push r9
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

    mov rdi, [rsp + 12*8]
    mov rsi, [rsp + 11*8]
    mov rdx, [rsp + 10*8]
    mov rcx, [rsp + 9*8]
    mov r8,  [rsp + 8*8]
    mov r9,  [rsp + 7*8]

    call syscall_dispatch

    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    pop r9
    pop r8
    pop r10
    pop rdx
    pop rsi
    pop rdi
    add rsp, 8

    pop rcx
    add rsp, 8
    pop r11

    pop rsp

    o64 sysret

global resume_to_usermode
resume_to_usermode:
    mov rsp, rcx

    push qword 0x1B
    push rsi
    push qword 0x202
    push qword 0x23
    push rdx

    mov rax, rdi

    xor rbx, rbx
    xor rcx, rcx
    xor rdx, rdx
    xor rsi, rsi
    xor rdi, rdi
    xor rbp, rbp
    xor r8, r8
    xor r9, r9
    xor r10, r10
    xor r11, r11
    xor r12, r12
    xor r13, r13
    xor r14, r14
    xor r15, r15

    iretq

return_to_usermode:

    push qword 0x1B
    push rsi
    push qword 0x202
    push qword 0x23
    push rdi

    xor rax, rax
    xor rbx, rbx
    xor rcx, rcx
    xor rdx, rdx
    xor rsi, rsi
    xor rdi, rdi
    xor rbp, rbp
    xor r8, r8
    xor r9, r9
    xor r10, r10
    xor r11, r11
    xor r12, r12
    xor r13, r13
    xor r14, r14
    xor r15, r15

    iretq
