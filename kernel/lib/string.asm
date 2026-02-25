[BITS 64]

section .text

global memcpy_fast
global memset_fast
global memcmp_fast

memcpy_fast:
    mov rax, rdi
    mov rcx, rdx

    shr rcx, 3
    rep movsq

    mov rcx, rdx
    and rcx, 7
    rep movsb

    ret

memset_fast:
    mov rax, rdi
    push rdi

    movzx eax, sil
    mov ah, al
    mov ecx, eax
    shl rax, 16
    or ax, cx
    mov ecx, eax
    shl rax, 32
    or rax, rcx

    mov rcx, rdx
    shr rcx, 3
    rep stosq

    mov rcx, rdx
    and rcx, 7
    rep stosb

    pop rax
    ret

memcmp_fast:
    mov rcx, rdx
    xor eax, eax

    test rcx, rcx
    jz .equal

    repe cmpsb
    je .equal

    movzx eax, byte [rdi - 1]
    movzx ecx, byte [rsi - 1]
    sub eax, ecx

.equal:
    ret
